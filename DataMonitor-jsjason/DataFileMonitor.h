#pragma once
#include <string>
#include <map>
#include <filesystem>
#include <functional>
#include "json.h"

// 파일 감시 결과: 레코드 수 + 그룹별 집계
struct FileStats {
    bool   fileExists  = false;
    size_t recordCount = 0;
    std::map<std::string, int> groups;  // 예: status -> count
    std::string parseError;
};

using StatsParser = std::function<FileStats(const JsonValue&)>;

// JSON 파일 하나를 감시하는 클래스.
// poll() 호출 시 last_write_time을 비교해 변경 여부를 반환하고, 변경 시 자동으로 재파싱한다.
class DataFileMonitor {
    std::string   path_;
    std::string   label_;
    StatsParser   parser_;

    std::filesystem::file_time_type lastWriteTime_{};
    FileStats     stats_;
    bool          changed_ = false;

    void loadStats() {
        stats_.parseError.clear();
        try {
            JsonValue root = JsonParser::fromFile(path_);
            stats_ = parser_(root);
            stats_.fileExists = true;
        }
        catch (const std::exception& e) {
            stats_ = {};
            stats_.fileExists = std::filesystem::exists(path_);
            stats_.parseError = e.what();
        }
    }

public:
    DataFileMonitor(std::string path, std::string label, StatsParser parser)
        : path_(std::move(path)), label_(std::move(label)), parser_(std::move(parser))
    {
        if (std::filesystem::exists(path_))
            lastWriteTime_ = std::filesystem::last_write_time(path_);
        loadStats();
    }

    // 변경 여부 확인 및 필요 시 재로드. 변경이 있었으면 true 반환.
    bool poll() {
        if (!std::filesystem::exists(path_)) {
            bool was = stats_.fileExists;
            stats_   = {};
            changed_ = was;
            return changed_;
        }
        auto wt = std::filesystem::last_write_time(path_);
        if (wt != lastWriteTime_) {
            lastWriteTime_ = wt;
            loadStats();
            changed_ = true;
            return true;
        }
        changed_ = false;
        return false;
    }

    const std::string& label()      const { return label_; }
    const std::string& path()       const { return path_; }
    const FileStats&   stats()      const { return stats_; }
    bool               wasChanged() const { return changed_; }

    // 변경이 한 번도 없으면 default-constructed (epoch)
    std::filesystem::file_time_type lastWriteTime() const { return lastWriteTime_; }
};
