#pragma once
#include "codes.h"
#include <chrono>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>

namespace qr_attendance {

struct Image {
    std::string url, token, manualCode, png;
    std::chrono::milliseconds refresh_in, valid_for;

    void save_png(const std::string& path) const;
};

class Module {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds rotation{CHANGE_SECONDS};
    static constexpr std::chrono::seconds lifetime{VALID_SECONDS};

    Module() = default;
    explicit Module(std::function<Clock::time_point()> get_time);

    Image current(const std::string& lesson_id, const std::string& lesson_link);
    bool accepts(const std::string& lesson_id, const std::string& entered_code) const;
    bool mayTry(int student_id);
    void recordMiss(int student_id);
    void close(const std::string& lesson_id);

private:
    struct Code {
        std::string token, digits;
        Clock::time_point created;
    };

    struct Lesson {
        std::string link, png;
        std::deque<Code> codes;
    };

    struct Attempts {
        int mistakes = 0;
        Clock::time_point start;
    };

    std::unordered_map<std::string, Lesson> lessons;
    std::unordered_map<int, Attempts> attempts;
    std::function<Clock::time_point()> now = Clock::now;
    mutable std::mutex data_mutex;

    void remove_expired(Clock::time_point current_time);
    static std::string new_token();
    static std::string manual_code();
    static bool correct_link(const std::string& link);
    static std::string make_png(const std::string& link);
};

}
