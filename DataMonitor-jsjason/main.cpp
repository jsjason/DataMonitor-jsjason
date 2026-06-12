#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <conio.h>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <filesystem>
#include "DataFileMonitor.h"

// ── 콘솔 헬퍼 ───────────────────────────────────────────────────────────────

static HANDLE hCon = INVALID_HANDLE_VALUE;

enum class Color : WORD {
    Default = 7, Green = 10, Yellow = 14, Red = 12, Cyan = 11, White = 15
};

static void setColor(Color c) {
    if (hCon != INVALID_HANDLE_VALUE)
        SetConsoleTextAttribute(hCon, static_cast<WORD>(c));
}

static void resetColor() { setColor(Color::Default); }

static void printSep(char c = '=', int len = 62) {
    std::cout << std::string(len, c) << '\n';
}

static std::string nowString() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &t);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

static std::string fileTimeToString(std::filesystem::file_time_type ft) {
    // file_time_type → system_clock (MSVC file_clock 호환 변환)
    auto stp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        ft - std::filesystem::file_time_type::clock::now()
           + std::chrono::system_clock::now());
    std::time_t t = std::chrono::system_clock::to_time_t(stp);
    std::tm tm{};
    localtime_s(&tm, &t);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

// ── Stats 파서 ───────────────────────────────────────────────────────────────

// JSON 배열에서 지정 필드 값의 빈도를 집계
static FileStats parseByStatusField(const JsonValue& root, const std::string& field) {
    FileStats s;
    if (!root.isArray()) {
        s.parseError = "루트가 배열이 아닙니다";
        return s;
    }
    s.recordCount = root.aval.size();
    for (const auto& item : root.aval) {
        if (item.isObject() && item.contains(field))
            ++s.groups[item.at(field).getString()];
    }
    return s;
}

// ── 대시보드 렌더러 ─────────────────────────────────────────────────────────

static void renderDashboard(const std::vector<DataFileMonitor>& monitors,
                            const std::string& lastRefresh)
{
    system("cls");

    printSep('=', 62);
    setColor(Color::White);
    std::cout << "  생산주문관리 - 데이터 파일 모니터\n";
    resetColor();
    std::cout << "  현재시각: " << nowString()
              << "   [Q] 종료   [R] 새로고침\n";
    printSep('=', 62);

    for (size_t i = 0; i < monitors.size(); ++i) {
        const auto& mon = monitors[i];
        const auto& st  = mon.stats();

        std::cout << '\n';

        // 파일 제목 행
        setColor(Color::Cyan);
        std::cout << " [" << (i + 1) << "]  " << mon.label();
        resetColor();

        if (mon.wasChanged()) {
            setColor(Color::Yellow);
            std::cout << "   ★ 변경 감지";
            resetColor();
        }
        std::cout << '\n';
        printSep('-', 62);

        if (!st.fileExists) {
            setColor(Color::Red);
            std::cout << "      파일 없음: " << mon.path() << '\n';
            resetColor();
        }
        else if (!st.parseError.empty()) {
            setColor(Color::Red);
            std::cout << "      파싱 오류: " << st.parseError << '\n';
            resetColor();
        }
        else {
            std::cout << "      경로      : " << mon.path() << '\n';

            auto wt = mon.lastWriteTime();
            bool hasTime = (wt != std::filesystem::file_time_type{});
            std::cout << "      최종 변경 : "
                      << (hasTime ? fileTimeToString(wt) : "-") << '\n';

            std::cout << "      레코드    : ";
            setColor(Color::Green);
            std::cout << st.recordCount << "건";
            resetColor();
            std::cout << '\n';

            if (!st.groups.empty()) {
                std::cout << "      상태 분포 : ";
                bool first = true;
                for (const auto& [status, count] : st.groups) {
                    if (!first) std::cout << "  ";
                    first = false;
                    std::cout << status << '(' << count << ')';
                }
                std::cout << '\n';
            }
        }
    }

    std::cout << '\n';
    printSep('=', 62);
    std::cout << "  마지막 갱신: " << lastRefresh << '\n';
    printSep('=', 62);
    std::cout << '\n';
}

// ── 진입점 ───────────────────────────────────────────────────────────────────

int main() {
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
    hCon = GetStdHandle(STD_OUTPUT_HANDLE);

    std::vector<DataFileMonitor> monitors;

    monitors.emplace_back(
        "orders.json",
        "orders.json       [생산주문]",
        [](const JsonValue& root) {
            return parseByStatusField(root, "status");
        }
    );
    monitors.emplace_back(
        "materials.json",
        "materials.json    [자재현황]",
        [](const JsonValue& root) {
            return parseByStatusField(root, "status");
        }
    );

    std::string lastRefresh = nowString();
    renderDashboard(monitors, lastRefresh);

    for (;;) {
        int ch = _getch();
        if (ch == 'q' || ch == 'Q') break;
        if (ch == 'r' || ch == 'R') {
            for (auto& m : monitors) m.poll();
            lastRefresh = nowString();
            renderDashboard(monitors, lastRefresh);
        }
    }

    system("cls");
    std::cout << "모니터 종료.\n";
    return 0;
}
