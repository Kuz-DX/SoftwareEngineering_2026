# SD 모듈과 C11 구현 대응표

구현의 기준은 [Structure Chart](../SD/structure_chart.md), [Transform Analysis](../SD/transform_analysis.md), [Level 4 FSM](../SA/DFD/dfd_level_4_fsm.md)이다. 표의 호출 관계는 각 모듈이 직접 호출하는 SD 모듈을 나타낸다.

| SA 프로세스 | SD 모듈 | C 구현 | 호출 관계와 책임 |
|---|---|---|---|
| 0, 2 | Main | [main.c](../../src/main.c) · `main` | 초기 명령을 표시한다. 매 틱에 GenerateTick → 새 샘플이 있을 때 CaptureSensorValues → Controller 순서로 실행한다. |
| 2.1 | GenerateTick | [tick.c](../../src/tick.c) · `GenerateTick(void)` | 호출마다 논리 시계를 한 틱 진행한다. 호스트가 출력에 붙이는 틱 번호도 이 시계에서 읽는다. |
| 1 | CaptureSensorValues | [sensors.c](../../src/sensors.c) · `CaptureSensorValues(void)` | 도착한 샘플을 읽고 해당 센서의 Update 함수만 호출한다. |
| 1.1 | UpdateFrontSensor | `sensors.c` · `UpdateFrontSensor(bool)` | 전방 인터럽트로 전달된 최신값을 저장한다. |
| 1.2 | UpdateLeftSensor | `sensors.c` · `UpdateLeftSensor(bool)` | 왼쪽 주기 샘플이 도착하면 왼쪽 값만 바꾼다. |
| 1.3 | UpdateRightSensor | `sensors.c` · `UpdateRightSensor(bool)` | 오른쪽 주기 샘플이 도착하면 오른쪽 값만 바꾼다. |
| 1.4 | UpdateDustSensor | `sensors.c` · `UpdateDustSensor(bool)` | 먼지 주기 샘플이 도착하면 먼지 값만 바꾼다. |
| 2.2.1 | ReadLatestSensorValues | `sensors.c` · `ReadLatestSensorValues(void)` | 기본값이 모두 false인 D1의 네 값을 복사해 반환한다. |
| 2.2, 2.2.2 | Controller | [controller.c](../../src/controller.c) · `Controller(void)` | ReadLatestSensorValues를 한 번 호출하고 상태를 한 번 전이한 뒤 IssueActuatorCommands를 한 번 호출한다. |
| 3 | IssueActuatorCommands | [actuators.c](../../src/actuators.c) · `IssueActuatorCommands(Direction, CleanMode)` | 선택된 명령을 CommandDirection, CommandCleanerMode 순서로 전달한다. |
| 3.1 | CommandDirection | `actuators.c` · `CommandDirection(Direction)` | 주행 명령을 모터 출력 포트에 전달한다. |
| 3.2 | CommandCleanerMode | `actuators.c` · `CommandCleanerMode(CleanMode)` | 청소 모드를 클리너 출력 포트에 전달한다. |

## 상태 소유권과 경계

`controller.c`가 일곱 FSM 상태, `turn_count`, `cleanup_count`, `dust_during_turn`을 소유한다. 같은 번역 단위의 비공개 함수가 회전, 전진 강화 청소, 후진, 후진 중 강화 청소의 전이 규칙을 나누어 처리한다. 각 도착 상태가 발행할 명령 쌍은 `Controller`의 표에 한 번씩 정의했다.

센서 저장소는 `sensors.c`에 있고, 외부에는 값의 복사본만 전달된다. [모듈 인터페이스](../../include/rvc.h)와 [센서·액추에이터 포트](../../include/rvc_ports.h)를 통해 테스트가 센서 도착과 명령 전달을 관찰할 수 있다.

## 호스트 실행 가정

SA의 초기값, 우선순위와 틱 계산은 Level 4 FSM의 해석을 따른다. 부팅 시 모터와 클리너 출력은 `forward clean_on`이고 틱 번호는 0이다. 전방 인터럽트와 주기 센서의 실제 배선, 틱의 물리적 길이, 센서의 수집 주기는 미정이다.

[호스트 어댑터](../../src/host.c)는 한 줄을 한 논리 틱의 입력 구간으로 표현한다. 각 위치에 전방·왼쪽·오른쪽·먼지 순으로 `1`(감지), `0`(미감지), `-`(새 샘플 없음)을 쓴다. `----`도 한 틱을 진행한다. 줄 하나를 모두 읽은 뒤 샘플을 전달하므로 손상된 입력이 센서값을 일부만 바꾸는 일을 막는다. 여러 샘플이 틱 사이에 도착하는 경우는 포트 단위 테스트에서 별도로 검증한다. 틱 번호와 텍스트 형식은 호스트 관찰용이다. 도메인 출력은 SD에 정의된 Direction과 Clean이다.
