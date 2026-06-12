> **이 문서는 [CLAUDE.md](./CLAUDE.md)와 동일한 내용입니다.**

# DataMonitor-jsjason

생산주문관리 시스템 본 개발 전, JSON 파일 기반 **데이터 모니터링 PoC** 프로젝트.
두 개 이상의 JSON 데이터 파일 상태를 콘솔에서 수동 조회할 수 있는 관리자 도구다.

## 선행 PoC

- **DataPersistence-jsjason** — JSON 파일 영속성 처리 PoC. `json.h`를 이 프로젝트에서 그대로 재사용한다.

## 프로젝트 구조

```
DataMonitor-jsjason/          ← git 저장소 루트
├── DataMonitor-jsjason.slnx  ← Visual Studio 솔루션
└── DataMonitor-jsjason/      ← C++ 프로젝트 디렉터리
    ├── json.h                ← 헤더 전용 JSON 파서/직렬화기 (DataPersistence에서 재사용)
    ├── DataFileMonitor.h     ← 제네릭 JSON 파일 감시자
    ├── main.cpp              ← Stats 파서 + 대시보드 렌더러 + 메인 루프
    ├── orders.json           ← 샘플 생산주문 데이터 (5건)
    ├── materials.json        ← 샘플 자재현황 데이터 (8건)
    ├── DataMonitor-jsjason.vcxproj
    └── DataMonitor-jsjason.vcxproj.filters
```

## 빌드 환경

- **언어**: C++20
- **플랫폼**: Windows x64
- **툴체인**: MSVC v145 (Visual Studio 2022 / VS 18)
- **빌드**: MSBuild

빌드 결과물: `DataMonitor-jsjason\x64\Debug\DataMonitor-jsjason.exe`

## 동작 방식

1. 시작 시 감시 대상 파일을 모두 읽어 초기 대시보드를 출력한다.
2. `_getch()` 블로킹 대기 — 키 입력을 기다린다.
   - `R` / `r` — 각 파일을 `poll()` 후 대시보드를 다시 그린다.
   - `Q` / `q` — 종료.

자동 갱신은 없다. 수동 `R` 키 조회만 지원한다.

## 핵심 설계

### 컴포넌트

| 파일 | 역할 |
|------|------|
| `json.h` | `JsonValue` 구조체 + `JsonParser` 클래스. 외부 라이브러리 없이 파싱·직렬화 구현 |
| `DataFileMonitor.h` | `FileStats` 구조체 + `DataFileMonitor` 클래스. 파일 경로·레이블·`StatsParser` 람다를 받아 `poll()` 호출 시 `last_write_time` 비교 후 변경 시 자동 재파싱 |
| `main.cpp` | `parseByStatusField()` 파서 함수, `renderDashboard()` 렌더러, `main()` 루프 |

### DataFileMonitor

```cpp
// 생성: 파일 경로, 표시 레이블, StatsParser 람다
DataFileMonitor mon("orders.json", "orders.json [생산주문]",
    [](const JsonValue& root) { return parseByStatusField(root, "status"); });

mon.poll();          // last_write_time 비교 → 변경 시 재파싱, true 반환
mon.wasChanged();    // 마지막 poll()에서 변경이 있었는지
mon.stats();         // FileStats { fileExists, recordCount, groups, parseError }
```

`StatsParser`는 `std::function<FileStats(const JsonValue&)>` typedef다.
파일 종류마다 다른 집계 로직을 람다로 주입할 수 있다.

### 데이터 파일 형식

**orders.json** — `status` 필드 기준 집계 (대기 / 진행중 / 완료 / 취소)

```json
[
  {
    "createdAt": "2026-06-10 08:00:00",
    "id": 1,
    "orderNumber": "PO-2026-001",
    "productName": "제품A",
    "quantity": 100,
    "status": "완료"
  }
]
```

**materials.json** — `status` 필드 기준 집계 (정상 / 부족 / 입고예정 / 재고없음)

```json
[
  {
    "id": 1,
    "materialCode": "MAT-001",
    "materialName": "원자재A",
    "minStockQty": 100,
    "status": "정상",
    "stockQty": 500,
    "unit": "kg"
  }
]
```

### 대시보드 출력 예시

```
==============================================================
  생산주문관리 - 데이터 파일 모니터
  현재시각: 2026-06-12 11:05:23   [Q] 종료   [R] 새로고침
==============================================================

 [1]  orders.json       [생산주문]   ★ 변경 감지
--------------------------------------------------------------
      경로      : orders.json
      최종 변경 : 2026-06-12 11:05:20
      레코드    : 5건
      상태 분포 : 대기(2)  진행중(2)  완료(1)

 [2]  materials.json    [자재현황]
--------------------------------------------------------------
      경로      : materials.json
      최종 변경 : 2026-06-12 10:55:00
      레코드    : 8건
      상태 분포 : 부족(2)  입고예정(1)  재고없음(1)  정상(4)

==============================================================
  마지막 갱신: 2026-06-12 11:05:23
==============================================================
```

## 빌드 설정 주의사항

- **`/utf-8` 컴파일러 플래그 필수**: 소스 파일에 한글이 포함되어 있어 MSVC 기본 코드 페이지(CP949)가 아닌 UTF-8로 읽도록 강제한다. 모든 `ItemDefinitionGroup`의 `<AdditionalOptions>`에 설정되어 있다.
- **`NOMINMAX` 정의 필수**: `<windows.h>` 포함 시 `min`/`max` 매크로가 `std::numeric_limits`와 충돌한다. `main.cpp` 상단에 `#define NOMINMAX`가 선언되어 있다.
- **`file_time_type` → `system_clock` 변환**: 이 프로젝트에 사용된 MSVC 버전은 `std::chrono::file_clock::to_sys()`를 지원하지 않는다. 대신 duration 오프셋 연산으로 변환한다.

  ```cpp
  auto stp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
      ft - std::filesystem::file_time_type::clock::now()
         + std::chrono::system_clock::now());
  ```

- **JSON 파일 위치**: 실행 파일의 현재 작업 디렉터리에서 읽는다. Visual Studio 디버깅 시 프로젝트 디렉터리(`DataMonitor-jsjason/`)가 기준이 된다.

## 한글 콘솔 출력

```cpp
SetConsoleCP(CP_UTF8);
SetConsoleOutputCP(CP_UTF8);
```

`chcp 65001` 터미널 또는 Visual Studio 디버거에서 정상 표시된다.

## 파일 추가 방법

감시 대상 파일을 늘리려면 `main.cpp`의 `monitors` 초기화 블록에 한 줄 추가하면 된다.

```cpp
monitors.emplace_back(
    "machines.json",
    "machines.json     [설비현황]",
    [](const JsonValue& root) {
        return parseByStatusField(root, "operationStatus");
    }
);
```
