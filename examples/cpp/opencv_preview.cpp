// Preview the PS Eye with OpenCV, toggle edge detection, and save PNG snapshots.

#include <opencv2/highgui.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
volatile std::sig_atomic_t stopped = 0;

void stop_capture(int) {
    stopped = 1;
}

void save_png(const fs::path& path, const cv::Mat& image) {
    std::vector<unsigned char> png;
    if (!cv::imencode(".png", image, png)) {
        throw std::runtime_error("Could not encode a PNG.");
    }
    if (!path.parent_path().empty()) {
        fs::create_directories(path.parent_path());
    }
    // Exclusive creation prevents a snapshot from replacing an existing file.
    std::FILE* output = std::fopen(path.c_str(), "wbx");
    if (!output) {
        throw std::runtime_error("Cannot create " + path.string() + "; check permissions or an existing file.");
    }
    const bool written = std::fwrite(png.data(), 1, png.size(), output) == png.size();
    const bool closed = std::fclose(output) == 0;
    if (!written || !closed) {
        throw std::runtime_error("Could not finish writing " + path.string());
    }
    std::cout << "Saved: " << path << '\n';
}

int main(int argc, char** argv) {
    const char* keys =
        "{help h    |      | Show usage }"
        "{device    |      | Camera path; defaults to CAM or the PS Eye stable path }"
        "{input     |      | Read a saved video instead of the camera }"
        "{frames    | 0    | Maximum frames; 0 runs until quit or end of file }"
        "{headless  | false| Process without a window }"
        "{edges     | false| Start with edge detection enabled }"
        "{output    |      | Save the last displayed frame to a new PNG }";
    cv::CommandLineParser parser(argc, argv, keys);
    parser.about("PS Eye preview: q/Esc quits, e toggles edges, s saves a snapshot.");
    if (parser.has("help")) {
        parser.printMessage();
        return 0;
    }
    std::string device = parser.get<std::string>("device");
    const std::string input = parser.get<std::string>("input");
    const std::string output = parser.get<std::string>("output");
    const int limit = parser.get<int>("frames");
    const bool headless = parser.get<bool>("headless");
    bool edges = parser.get<bool>("edges");
    if (!parser.check() || limit < 0 || limit > 99999) {
        parser.printErrors();
        std::cerr << "Use --frames=0 through --frames=99999. See --help.\n";
        return 2;
    }
    if (device.empty()) {
        const char* environment = std::getenv("CAM");
        device = environment ? environment :
            "/dev/v4l/by-id/usb-OmniVision_Technologies__Inc._USB_Camera-B4.09.24.1-video-index0";
    }

    std::signal(SIGINT, stop_capture);
    std::signal(SIGTERM, stop_capture);
    try {
        if (!output.empty() && (fs::path(output).extension() != ".png" || fs::exists(output))) {
            throw std::runtime_error("--output must name a new .png file.");
        }
        // VideoCapture releases its device automatically when it leaves this scope.
        cv::VideoCapture capture;
        if (input.empty()) {
            if (!capture.open(device, cv::CAP_V4L2)) {
                throw std::runtime_error("Cannot open camera; check attachment and video group membership.");
            }
            capture.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('Y', 'U', 'Y', 'V'));
            capture.set(cv::CAP_PROP_FRAME_WIDTH, 320);
            capture.set(cv::CAP_PROP_FRAME_HEIGHT, 240);
            capture.set(cv::CAP_PROP_FPS, 30);
            // Drivers may substitute a mode, so inspect the negotiated settings.
            if (capture.get(cv::CAP_PROP_FRAME_WIDTH) != 320 ||
                capture.get(cv::CAP_PROP_FRAME_HEIGHT) != 240 ||
                std::abs(capture.get(cv::CAP_PROP_FPS) - 30) > 0.5 ||
                capture.get(cv::CAP_PROP_FOURCC) != cv::VideoWriter::fourcc('Y', 'U', 'Y', 'V')) {
                throw std::runtime_error("Camera did not accept 320x240 YUYV at 30 fps.");
            }
            cv::Mat warmup;
            for (int i = 0; i < 30 && !stopped; ++i) {
                if (!capture.read(warmup)) {
                    throw std::runtime_error("Camera stopped during exposure warmup.");
                }
            }
        } else if (!capture.open(input, cv::CAP_FFMPEG)) {
            throw std::runtime_error("Cannot open input video: " + input);
        }

        const std::string window = "PS Eye: q quit, e edges, s snapshot";
        if (!headless) {
            cv::namedWindow(window, cv::WINDOW_AUTOSIZE);
        }
        cv::Mat frame, displayed;
        int count = 0;
        while (!stopped && (limit == 0 || count < limit)) {
            if (!capture.read(frame) || frame.empty()) {
                if (input.empty()) {
                    throw std::runtime_error("Camera stopped; check attachment and rerun the program.");
                }
                break;
            }
            ++count;
            if (edges) {
                cv::Mat gray, blurred;
                cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
                cv::GaussianBlur(gray, blurred, cv::Size(5, 5), 0);
                cv::Canny(blurred, displayed, 50, 150);
            } else {
                displayed = frame;
            }
            if (headless) {
                continue;
            }
            cv::imshow(window, displayed);
            // waitKey also handles the window's events; imshow alone is insufficient.
            const int key = cv::waitKey(1) & 0xff;
            if (key == 'q' || key == 27 || cv::getWindowProperty(window, cv::WND_PROP_VISIBLE) < 1) {
                break;
            }
            if (key == 'e') {
                edges = !edges;
            }
            if (key == 's') {
                const auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
                save_png(fs::path("artifacts/captures") / ("opencv-" + std::to_string(stamp) + ".png"), displayed);
            }
        }
        if (!output.empty() && !displayed.empty()) {
            save_png(output, displayed);
        }
        if (!headless) {
            cv::destroyAllWindows();
        }
        if (count == 0 && !stopped) {
            throw std::runtime_error("No video frames were received.");
        }
        std::cout << "Processed " << count << " frames.\n";
        return stopped ? 130 : 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
