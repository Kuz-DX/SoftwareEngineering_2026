# RVC 구현 검증 결과

2026-11-29 기준으로 일반 빌드와 커버리지 빌드에서 각각 **43개 테스트가 모두 통과**했다. 사용 도구는 GCC/G++ 15.2.0, CMake/CTest 4.4.3, GoogleTest 1.17.0, Python 3.12.7과 pycparser 3.0이다.

| 운영 C 코드 전체 | 충족 수 / 전체 | 커버리지 |
|---|---:|---:|
| Statement | 105 / 106 | 99.06% |
| Branch | 88 / 90 | 97.78% |
| Masking MC/DC · 양쪽 독립 결과가 확인된 조건 | 39 / 40 | 97.50% |
| gcov MC/DC · 독립 조건 결과 | 79 / 80 | 98.75% |
| Line | 155 / 156 | 99.36% |

6개 운영 C 소스 전체를 집계했다. 분모가 있는 모든 파일에서 세 요구 지표가 각각 90% 이상이다. 도달하지 않은 항목은 FSM에 정의된 상태 밖으로 벗어날 경우의 방어 반환과 호스트의 `printf` 자체 실패 경로다. 출력 파이프가 닫혀 `fflush`가 실패하는 경로는 실행했다. 파일별 분자·분모와 미충족 위치는 [커버리지 보고서](coverage_report.md)에 있다.

## 테스트와 요구사항 대응

PR 번호는 [Process Specification](../SA/process_specification.md)의 표기를 따른다. 회전 사례는 두 방향 각각에서 먼지 없음, 진입, 중간, 세 번째 명령, 완료 판정 틱을 시험한다. 강화 청소 종료 사례는 전진·정지 두 상태 각각에서 최신 장애물에 따른 네 가지 출력을 시험한다.

| 검증 대상 | PR | 테스트와 기대 결과 |
|---|---|---|
| 시작 및 자동 청소 범위 | 1, 2, 6, 7, 12 | `Host.startup`, `Cleaning.SideObstaclesAloneAllowForwardCleaning`. 틱 0은 전진·일반 청소이며 옆쪽 장애물만 감지해도 전진을 유지한다. 청소·물걸레의 제어 출력은 SA가 정의한 단일 Clean 모드다. |
| 독립적인 입력과 최신값 | 8 | `Sensors.OnlyNewSamplesReplaceLatestValues`, `Cleaning.SensorArrivalsBetweenTicksUseLatestValuesWithoutIssuingCommands`, `Host.partial`, `Host.independent`. 샘플이 없는 센서는 이전 값을 유지하고, 같은 센서의 여러 샘플 중 마지막 값이 다음 결정에 쓰인다. |
| 회피 방향, 우선순위, 회전 시간 | 3, 4, 9, 10, 13, 17 | `TurnTiming` 10개 사례와 `Host.right`. 좌우 회전 명령은 정확히 3번이며 종료 시 먼지 이력에 따라 `forward clean_on` 또는 `forward clean_up`을 낸다. |
| 후진과 탈출 | 4, 9, 14 | `Cleaning.BackwardUsesSideClearanceBeforeDust`, `Cleaning.BackwardTakesOnlyClearRightSide`. 양쪽이 막히면 후진을 유지하며 공간이 생기면 먼지보다 회전을 먼저 처리한다. |
| 강화 청소·장애물 정지·종료 | 5, 11, 12, 13, 15 | `CleanupExit` 8개 사례, `Cleaning.StopDuringBoostPersistsUntilDustClears`, `Cleaning.FrontObstacleOnActivationBoundaryStopsImmediately`, `Cleaning.PersistentDustRenewsForwardBoost`, `Host.dust`. 정지 후 전방이 열려도 먼지가 남아 있으면 정지를 유지한다. |
| 후진 중 먼지와 재출발 | 11, 13, 16 | `Cleaning.BackwardDustPauseHasThreeTicksEvenIfDustPersists`. 먼지가 남아도 3틱 후 후진을 한 번 발행하며 먼지가 일찍 사라져도 먼저 후진한다. |
| 명령 전달 | 2, 12, 13 | `Actuators.DeliverBothCommandsOnceInOrder`와 FSM 테스트가 모터 → 클리너 순서, 값, 틱당 발행 횟수를 검사한다. |
| 호스트 입력·출력 오류 | 호스트 경계 | 빈 줄, 잘린 입력, 잘못된 기호, 초과 필드, CR/LF, 입력 읽기 실패, 시작 및 실행 중 출력 단절을 시험한다. `HostStream`은 네 번째 필드 직후 읽기 오류가 발생해도 직전 완전한 프레임을 유지하는지 확인한다. |

테스트 구성은 컨트롤러·센서·액추에이터 GoogleTest 28개, C 스트림 경계 GoogleTest 2개, 실제 실행 파일을 구동하는 CTest 사례 13개이다. [모듈 단위 테스트](../../tests/rvc_tests.cpp) · [스트림 테스트](../../tests/host_stream_tests.cpp) · [실행 파일 테스트](../../tests/host_tests.py)

## TDD 실행 기록

| 단계 | RED에서 관찰한 실패 | GREEN에서 관찰한 결과 |
|---|---|---|
| 센서 저장과 명령 전달 | 미구현 함수에서 센서값이 모두 false였고 명령 기록이 비어 두 테스트가 실패했다. | 센서별 최신값 저장과 순차 전달 구현 후 2개 통과 |
| FSM | Controller가 명령을 발행하지 않아 추가한 FSM 사례 25개가 실패했다. | 상태 전이와 출력표 구현 후 27개 통과 |
| 실행 루프 | 임시 main이 초기값과 틱 출력을 발행하지 않아 호스트 사례 9개가 실패했다. | 호스트 입출력과 논리 틱 연결 후 36개 통과 |
| 회귀 및 커버리지 보강 | 입력 스트림의 일부 조건과 출력 오류 경로가 미실행 상태였다. | 호스트 경계, 오류, 틱 사이의 독립 입력을 추가로 검증해 최종 43개 통과 |

출력만으로는 정지 중 강화 청소가 몇 번째 활성화인지 구분할 수 없다. GDB로 최종 계측 바이너리의 `IssueActuatorCommands` 진입 시점을 관찰해 연속된 14틱의 상태와 카운터를 기대값과 비교했다. 틱 1~7의 `cleanup_count`는 `1, 2, 3, 1, 2, 3, 1`이었다. 틱 3에서 정지로 바뀌어도 카운터가 이어졌다. 틱 10~12의 후진 중 정지 강화 청소는 `1, 2, 3`이었으며, 틱 13에는 후진, 틱 14에는 새 활성화의 첫 틱을 관찰했다. 이 디버거 관찰은 커버리지 집계와 별개로 실행했다.

## 재현

저장소 루트에서 GCC/G++, CMake 3.24 이상, Ninja, Python 3.9 이상 및 pycparser를 사용한다. 커버리지에는 `-fcondition-coverage`를 지원하는 GCC 14 이상과 같은 버전의 gcov가 필요하다. GoogleTest는 설치된 패키지 또는 CMake가 받는 고정 버전으로 빌드한다. 오프라인에서는 구성 명령에 `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<GoogleTest 소스 경로>`를 추가한다.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure

cmake -S . -B build-coverage -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DRVC_COVERAGE=ON
python tests/coverage.py build-coverage --report artifacts/Implementation/coverage_report.md
```

검증한 Windows 환경에서는 GCC가 사용자 임시 경로의 한글을 처리하지 못해 아래와 같이 빌드 세션의 도구 경로와 임시 디렉터리를 먼저 설정했다. 커버리지 스크립트는 매번 빈 프로필 디렉터리에서 CTest를 실행하며, 미계측 파일·실패한 테스트·90% 미달 지표가 있으면 실패로 종료한다.

```powershell
$env:Path = "C:\mingw64\bin;C:\msys64-rvc\ucrt64\bin;" + $env:Path
$env:TMPDIR = '.'
$env:TMP = '.'
$env:TEMP = '.'
```

실행 예에서 두 번째 틱에 전방 장애물이 생기고, 세 번째 틱에 장애물이 사라진다. 로봇은 먼지가 사라지는 네 번째 틱에 전진을 재개한다.

```powershell
'0001','1---','0---','---0' | .\build\rvc.exe
```

```text
0 forward clean_on
1 forward clean_up
2 stop clean_up
3 stop clean_up
4 forward clean_on
```
