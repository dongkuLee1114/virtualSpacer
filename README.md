# virtualSpacer

디지털 환경에서 공간의 잔향을 만들어 내는 VST3 리버브 플러그인입니다.
C++와 Steinberg VST3 SDK로 구현했고, 2025 정통학술제에서 발표했습니다.

<!-- 스크린샷을 docs/screenshot.png 로 넣은 뒤 아래 줄의 주석을 해제하세요.
![virtualSpacer 화면](docs/screenshot.png)
-->

## 주요 기능

| 파라미터 | 범위 | 설명 |
|---|---|---|
| Room Size | 0 ~ 100 % | 콤 필터 지연 길이를 0.8 ~ 1.5배로 조절 |
| Decay | 0.4 ~ 12 s | 잔향 감쇠 시간 설정값 |
| Pre-Delay | 0 ~ 200 ms | 원음과 잔향 사이의 간격 |
| Low Cut | 20 ~ 500 Hz | 잔향 입력의 저역 제거 |
| High Cut | 3 ~ 20 kHz | 잔향 입력의 고역 제거, 값이 커질수록 잔향도 어두워짐 |
| Stereo Width | 0 ~ 100 % | Mid/Side 방식 폭 조절 (0 %는 모노, 50 %는 원래 폭) |
| Early/Late | E 100 ~ L 100 | 초기 확산음과 후기 잔향의 비율 |
| Mix | 0 ~ 100 % | 원음과 잔향의 비율 (equal-power) |

## 신호 처리 구조

```mermaid
flowchart LR
    IN[입력] --> PD[Pre-Delay] --> F[Low Cut / High Cut] --> D[입력 확산<br/>올패스 x2]
    D --> E[Early]
    D --> C[병렬 콤 필터 x6] --> O[출력 확산<br/>올패스 x2] --> T[Tail LPF]
    E --> B[Early/Late 혼합]
    T --> B --> W[Stereo Width<br/>Mid/Side] --> M[Dry/Wet Mix] --> OUT[출력]
    IN --> M
```

- Schroeder 방식을 바탕으로 채널마다 콤 필터 6개를 병렬로 배치했습니다.
- 좌우 채널의 지연 길이를 서로 다르게 잡아 스테레오 공간감을 만듭니다.
- 콤 필터의 피드백은 Decay 값에서 RT60 공식으로 계산합니다.
- 피드백 경로의 저역 통과 필터와 짧은 지연의 피드백 보정으로 금속성 울림을 줄였습니다.

## 빌드 방법 (Windows)

필요한 것: Visual Studio(C++ 데스크톱 개발), CMake 3.25 이상, Git

```bash
git clone --recursive https://github.com/steinbergmedia/vst3sdk.git C:/vst3sdk

cmake -S . -B build -Dvst3sdk_SOURCE_DIR=C:/vst3sdk -DSMTG_CREATE_PLUGIN_LINK=OFF
cmake --build build --config Release
```

`build/VST3/Release`에 생성된 `Virtualspacer2.vst3`를 `C:\Program Files\Common Files\VST3`로 복사한 뒤 DAW에서 플러그인을 다시 검색하세요.

## 폴더 구조

```
source/
  processor.*    오디오 처리(DSP)
  controller.*   파라미터 등록과 값 표시
  parameters.h   파라미터 ID
  entry.cpp      플러그인 진입점
resource/
  editor.uidesc  VSTGUI 화면 정의
```

## 기술 스택

C++ · VST3 SDK · VSTGUI · CMake

## 참고 및 라이선스

일부 개념과 알고리즘은 [Aether](https://github.com/Dougal-s/Aether)(MIT)와 [Reevr](https://github.com/tiagolr/reevr)(GPL-3.0)를 참고했습니다.
이 프로젝트는 [GPL-3.0](LICENSE)으로 배포합니다.

VST is a trademark of Steinberg Media Technologies GmbH.
