// Read PS Eye frames with GStreamer, report brightness, and save a grayscale snapshot.

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
volatile std::sig_atomic_t stopped = 0;

void stop_capture(int) {
    stopped = 1;
}

struct StopPipeline {
    void operator()(GstElement* pipeline) const {
        // Stop streaming before releasing the pipeline, including on exceptions.
        gst_element_set_state(pipeline, GST_STATE_NULL);
        gst_object_unref(pipeline);
    }
};

void check_bus(GstBus* bus) {
    GstMessage* message = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR);
    if (!message) {
        return;
    }
    GError* error = nullptr;
    gchar* debug = nullptr;
    gst_message_parse_error(message, &error, &debug);
    const std::string detail = error ? error->message : "Unknown GStreamer error.";
    g_clear_error(&error);
    g_free(debug);
    gst_message_unref(message);
    throw std::runtime_error(detail);
}

void save_pgm(const fs::path& path, const std::vector<guint8>& pixels) {
    if (!path.parent_path().empty()) {
        fs::create_directories(path.parent_path());
    }
    // PGM stores a short header and one byte per grayscale pixel.
    std::FILE* output = std::fopen(path.c_str(), "wbx");
    if (!output) {
        throw std::runtime_error("Cannot create " + path.string() + "; check permissions or an existing file.");
    }
    const bool header = std::fprintf(output, "P5\n320 240\n255\n") > 0;
    const bool written = std::fwrite(pixels.data(), 1, pixels.size(), output) == pixels.size();
    const bool closed = std::fclose(output) == 0;
    if (!header || !written || !closed) {
        throw std::runtime_error("Could not finish writing " + path.string());
    }
    std::cout << "Saved: " << path << '\n';
}

int main(int argc, char** argv) {
    gchar* device_arg = nullptr;
    gchar* output_arg = nullptr;
    gint frames = 150;
    gboolean test_source = FALSE;
    GOptionEntry options[] = {
        {"device", 0, 0, G_OPTION_ARG_FILENAME, &device_arg, "Camera path; defaults to CAM or the PS Eye path", "PATH"},
        {"frames", 0, 0, G_OPTION_ARG_INT, &frames, "Number of frames (default: 150)", "N"},
        {"output", 0, 0, G_OPTION_ARG_FILENAME, &output_arg, "Save the last frame to a new .pgm file", "FILE"},
        {"test-source", 0, 0, G_OPTION_ARG_NONE, &test_source, "Use synthetic video without a camera", nullptr},
        {nullptr, 0, 0, G_OPTION_ARG_NONE, nullptr, nullptr, nullptr},
    };
    GError* error = nullptr;
    GOptionContext* context = g_option_context_new("- process PS Eye frames with GStreamer");
    g_option_context_add_main_entries(context, options, nullptr);
    g_option_context_add_group(context, gst_init_get_option_group());
    const bool parsed = g_option_context_parse(context, &argc, &argv, &error);
    g_option_context_free(context);
    const char* environment = std::getenv("CAM");
    const std::string device = device_arg ? device_arg : environment ? environment :
        "/dev/v4l/by-id/usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0";
    const fs::path output = output_arg ? output_arg : "";
    g_free(device_arg);
    g_free(output_arg);
    if (!parsed || argc != 1 || frames < 1 || frames > 99999) {
        std::cerr << (error ? error->message : "Use --frames=1 through --frames=99999 and named options only.")
                  << " See --help.\n";
        g_clear_error(&error);
        return 2;
    }

    std::signal(SIGINT, stop_capture);
    std::signal(SIGTERM, stop_capture);
    try {
        if (!output.empty() && (output.extension() != ".pgm" || fs::exists(output))) {
            throw std::runtime_error("--output must name a new .pgm file.");
        }
        if (!test_source && !fs::is_character_file(device)) {
            throw std::runtime_error("Camera not found: " + device + ". Check USB attachment.");
        }
        const std::string description =
            std::string(test_source ? "videotestsrc is-live=true" : "v4l2src do-timestamp=true") +
            " name=source ! video/x-raw,format=YUY2,width=320,height=240,framerate=30/1 ! "
            "videoconvert ! video/x-raw,format=GRAY8 ! "
            "appsink name=frames sync=false max-buffers=2";
        std::unique_ptr<GstElement, StopPipeline> pipeline(gst_parse_launch(description.c_str(), &error));
        if (error) {
            const std::string detail = error->message;
            g_clear_error(&error);
            throw std::runtime_error("Cannot build pipeline: " + detail);
        }
        if (!pipeline) {
            throw std::runtime_error("Cannot build the GStreamer pipeline.");
        }
        std::unique_ptr<GstElement, decltype(&gst_object_unref)> source(
            gst_bin_get_by_name(GST_BIN(pipeline.get()), "source"), gst_object_unref);
        std::unique_ptr<GstElement, decltype(&gst_object_unref)> sink(
            gst_bin_get_by_name(GST_BIN(pipeline.get()), "frames"), gst_object_unref);
        std::unique_ptr<GstBus, decltype(&gst_object_unref)> bus(
            gst_element_get_bus(pipeline.get()), gst_object_unref);
        if (!source || !sink || !bus) {
            throw std::runtime_error("Pipeline elements are missing.");
        }
        // Set the device as a property so its path cannot change the pipeline syntax.
        if (!test_source) {
            g_object_set(source.get(), "device", device.c_str(), nullptr);
        }
        g_object_set(source.get(), "num-buffers", frames, nullptr);
        if (gst_element_set_state(pipeline.get(), GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
            check_bus(bus.get());
            throw std::runtime_error("Cannot start the capture pipeline.");
        }

        std::vector<guint8> pixels(320 * 240);
        auto last_frame_at = std::chrono::steady_clock::now();
        int count = 0;
        while (!stopped && count < frames) {
            // Short waits let Ctrl+C interrupt capture; a longer stall is an error.
            // Each pulled sample owns a reference that the smart pointer releases.
            std::unique_ptr<GstSample, decltype(&gst_sample_unref)> sample(
                gst_app_sink_try_pull_sample(GST_APP_SINK(sink.get()), GST_SECOND), gst_sample_unref);
            check_bus(bus.get());
            if (!sample) {
                if (gst_app_sink_is_eos(GST_APP_SINK(sink.get()))) {
                    break;
                }
                if (std::chrono::steady_clock::now() - last_frame_at > std::chrono::seconds(10)) {
                    throw std::runtime_error("No frame for 10 seconds; check USB attachment.");
                }
                continue;
            }
            GstVideoInfo info;
            gst_video_info_init(&info);
            // The caps and buffer are borrowed and remain valid while the sample lives.
            GstCaps* caps = gst_sample_get_caps(sample.get());
            GstBuffer* buffer = gst_sample_get_buffer(sample.get());
            if (!caps || !buffer || !gst_video_info_from_caps(&info, caps) ||
                GST_VIDEO_INFO_FORMAT(&info) != GST_VIDEO_FORMAT_GRAY8 ||
                GST_VIDEO_INFO_WIDTH(&info) != 320 || GST_VIDEO_INFO_HEIGHT(&info) != 240) {
                throw std::runtime_error("Expected 320x240 GRAY8 frames from appsink.");
            }
            GstVideoFrame mapped{};
            if (!gst_video_frame_map(&mapped, &info, buffer, GST_MAP_READ)) {
                throw std::runtime_error("Cannot map a video frame for reading.");
            }
            const auto* data = static_cast<const guint8*>(GST_VIDEO_FRAME_PLANE_DATA(&mapped, 0));
            const int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&mapped, 0);
            // Rows can contain padding, so copy pixels using the negotiated stride.
            for (int row = 0; row < 240; ++row) {
                std::copy_n(data + row * stride, 320, pixels.data() + row * 320);
            }
            gst_video_frame_unmap(&mapped);
            ++count;
            last_frame_at = std::chrono::steady_clock::now();
            if (count == 1 || count % 30 == 0 || count == frames) {
                const double mean = std::accumulate(pixels.begin(), pixels.end(), 0.0) / pixels.size();
                std::cout << "Frame " << count << ": brightness=" << std::fixed << std::setprecision(1)
                          << mean << "/255" << std::endl;
            }
        }
        if (!stopped && count != frames) {
            throw std::runtime_error("Stream ended before the requested frame count.");
        }
        if (!output.empty() && count > 0) {
            save_pgm(output, pixels);
        }
        std::cout << "Processed " << count << " frames.\n";
        return stopped ? 130 : 0;
    } catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << '\n';
        return 1;
    }
}
