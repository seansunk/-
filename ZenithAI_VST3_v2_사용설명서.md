# 🎛️ Zenith AI VST3 v2.0 — 완전 사용설명서

제작: **sea&sun · AI Sound Lab**  
연동 제니스: https://seansun-tamrakok.web.app  
연동 AI Sound Lab(지존): https://aimusicstudio.store  
빌드 키트(Drive): https://drive.google.com/file/d/15C-k4EeqOwJbA5mGO7pZdFu-ifTMKkhb/view?usp=drivesdk

> **한 줄 요약**: 기존에 쓰시는 **DAW(`SONAR X3` · 큐베이스 · FL스튜디오 · 에이블톤 · 스튜디오원 · 리퍼)** 안에 꽂아서, **곡의 음량·균형·위상을 실시간으로 재고 제니스 AI와 지존으로 바로 연결**하는 마스터링 비서 플러그인입니다.

---

## 1. 설치 파일(`Setup.exe`) 만들기 — 최초 1회, 약 5분 (`0원`)

지금 드라이브에 올라가 있는 `ZenithAI_VST3_BuildKit_v2.0.zip`은 **전체 소스코드 + 자동 빌드 설정**입니다.  
아래 순서대로 **GitHub(무료)**에 한 번만 올리면, **GitHub의 윈도우 서버가 진짜 설치 파일을 자동 생성**해 줍니다.

1. 드라이브에서 **`ZenithAI_VST3_BuildKit_v2.0.zip`**을 내려받아 PC 바탕화면에 압축을 풉니다.
   - 압축을 풀면 `.github`, `Source`, `installer`, `CMakeLists.txt`, `README_v2_설치및판매가이드.md`가 보입니다.
2. https://github.com 에 로그인 → 오른쪽 위 **`+` → `New repository`** 클릭.
   - **Repository name**: `zenith-ai-vst3`
   - 공개(`Public`) 또는 비공개(`Private`) 선택 후 **`Create repository`** 클릭.
3. 화면의 **`uploading an existing file`** 클릭 → 압축을 푼 안의 **모든 파일과 폴더(숨김 폴더 `.github` 포함!)**를 그대로 끌어다 놓고 **`Commit changes`** 클릭.
4. 위쪽 **`Actions`** 탭 클릭 → `Build Zenith AI VST3 v2.0 (x64 + x86) & Setup.exe` 실행 중(노란 동그라미) → **4~6분 뒤 초록 체크(✓)** 되면 클릭!
5. 맨 아래 **`Artifacts`**에서 내려받기:
   - **`ZenithAI-v2.0.0-Windows-x64`**: 일반/최신 64비트 DAW용 **`ZenithAI_Setup_v2.0.0_x64.exe`** + `Zenith AI.vst3`
   - **`ZenithAI-v2.0.0-Windows-x86-Legacy`**: 구형 32비트 `SONAR X3 x86`용 `Zenith AI.vst3`

---

## 2. PC 설치 & `SONAR X3`에서 불러오기

### 설치
- **`ZenithAI_Setup_v2.0.0_x64.exe`** 더블클릭 → `다음` → `완료`!
- 자동으로 아래 경로에 설치됩니다:
  - 플러그인: `C:\Program Files\Common Files\VST3\Zenith AI.vst3`
  - 단독 실행 프로그램: `바탕화면 → Zenith AI` 바로가기

*(Windows에서 파란색 경고창 "PC 보호"가 뜨면 → **`추가 정보` → `실행`** 누르시면 됩니다. 정식 판매량이 늘면 코드 서명 인증서로 이 경고도 없앨 수 있습니다.)*

### `SONAR X3`에서 열기
1. **`SONAR X3`** 실행 → 상단 메뉴 **`Edit` → `Preferences`**
2. 왼쪽 **`File` → `VST Settings`** 클릭
3. **`Scan VST Folders`**(또는 `Re-scan All Plug-ins`) 클릭 → `C:\Program Files\Common Files\VST3` 폴더가 목록에 있는지 확인 후 스캔 완료!
4. 작업 중인 프로젝트 열기 → **마스터 버스(또는 보컬/반주 트랙)의 `FX` 슬롯** 우클릭 → **`Insert Audio FX` → `VST3` → `sea&sun` → `Zenith AI`** 선택!

### 다른 DAW 경로 (공통 VST3 자동 인식)
- **Cubase / Nuendo**: 시작 시 자동 스캔 → FX 슬롯에서 `Zenith AI`
- **FL Studio**: `Options > Manage plugins > Find installed plugins`
- **Ableton Live**: `Options > Preferences > Plug-Ins > Rescan`
- **Studio One / Reaper**: 시작 시 자동 스캔

---

## 3. 화면 구성 & 숫자 읽는 법 (7가지 핵심 기능)

플러그인을 열면 **짙은 청록 + 금색 마스터링 계기판**이 나타납니다.

### ① 상단 4개 핵심 계기판
- **`LUFS (Momentary)`** — 귀가 실제로 느끼는 음량 크기입니다.
  - 스트리밍·유튜브는 보통 **`-14.0 LUFS`**, 재즈는 **`-16.0 LUFS`** 근처가 자연스럽습니다.
- **`TRUE PEAK`** — 스피커가 찢어질 수 있는 진짜 최대 피크입니다.
  - **`-1.0 dB` 이하**면 안전(청록색), **`-1.0 dB` 초과**면 위험(주황색 경고!).
- **`DYNAMIC (DR)`** — 큰 소리와 작은 소리의 숨결 차이(다이내믹 범위)입니다.
  - 숫자가 너무 낮으면(`4 dB` 미만) 답답하게 눌린 소리, 적당히 살아 있으면 라이브처럼 숨 쉬는 소리입니다.
- **`STEREO CORR`** — 좌/우 스피커 위상 균형(`-1.0` ~ `+1.0`)입니다.
  - **`+0.3 ~ +1.0`**: 안정적(청록색)
  - **`0.0` 미만**: 역상 위험(주황색 경고 — 모노/휴대폰 스피커에서 소리가 사라질 수 있음!)

### ② 가운데 `L/R Peak` & `3-Band` 에너지 균형
- **`L PEAK / R PEAK`**: 왼쪽·오른쪽 쏠림 확인
- **`LOW <250`**: 베이스·킥 저역 밀도 (너무 높으면 소리가 뭉치고 답답함)
- **`MID 250-4k`**: 보컬·피아노·기타 중심 대역 (가사 명료도의 핵심)
- **`HIGH >4k`**: 공기감·심벌·보컬 숨소리 (너무 낮으면 어둡고 먹먹함)

### ③ 맨 아래 `자동 한 줄 진단`
- 재생 중에 가장 시급한 문제 딱 1가지를 한글로 바로 알려 줍니다.
- 예: *"경고: True Peak -1.0 dBTP 초과! Output Trim을 -2.1 dB 줄이세요."*
- 예: *"진단: 저역(<250Hz)이 두텁습니다. 200~300Hz를 1.5~2dB 정리해 보세요."*

### ④ 상단 오른쪽 컨트롤
- **장르 선택 박스**: 8개 장르 중 하나를 고르면 목표 기준과 한 줄 조언이 바뀝니다.
- **`A/B 바이패스`**: 체크하면 플러그인 조절(Input/Output Trim)을 잠시 끄고 **원본 ↔ 조절 후**를 즉시 비교합니다.
- **`Auto Gain`**: 입력을 키워도 귀가 속지 않도록 출력 음량을 자동 보정해 줍니다.

### ⑤ 하단 3개 버튼
- **`제니스 AI 열기`**: 기본 브라우저로 제니스(`seansun-tamrakok.web.app`) 즉시 실행
- **`진단 리포트 복사`**: 지금 잰 **장르·LUFS·True Peak·DR·위상·3밴드·한 줄 평**을 전부 정리해 클립보드에 복사
- **`AI Sound Lab`**: 지존(ZIZON) / AI Sound Lab(`aimusicstudio.store`) 즉시 실행 — 별도 라이선스 키 없이 기존 계정·크레딧 연동!

---

## 4. 8대 장르 목표 기준표

| 장르 | 목표 LUFS | 권장 DR | 핵심 밸런스 기준 |
| --- | ---: | ---: | --- |
| **재즈 (Jazz)** | `-16.0` | `10~16 dB` | 어쿠스틱 숨결 유지 · 반주 `0.8` : 보컬 `1.0` : 간주 `1.2` |
| **발라드 (Ballad)** | `-14.0` | `8~13 dB` | 보컬 숨소리와 중역(1~3kHz) 따뜻함 우선 |
| **팝 (Pop)** | `-12.0` | `6~10 dB` | 단단한 저역 펀치 + 선명한 보컬 프레즌스 |
| **트로트 (Trot)** | `-13.0` | `7~11 dB` | 보컬 `1.0` 전면 배치 · 브라스/아코디언 간주 `1.2` |
| **찬양·CCM** | `-14.0` | `8~13 dB` | 넓은 공간감과 가사 명료도 최우선 |
| **EDM / 댄스** | `-9.0` | `4~8 dB` | 저역 60~120Hz 밀도와 스테레오 폭 균형 |
| **국악·퓨전** | `-15.0` | `9~15 dB` | 자연 잔향과 배음 보호 · 과도한 리미팅 금지 |
| **유튜브·스트리밍** | `-14.0` | `7~12 dB` | 플랫폼 표준 `-14 LUFS` · True Peak `-1.0 dBTP` 이하 |

---

## 5. 실전 30초 루틴 (믹싱/마스터링할 때)

1. 마스터 버스 맨 끝 슬롯에 **`Zenith AI`**를 꽂고 장르를 고릅니다.
2. 곡의 **후렴(가장 큰 부분)**을 10~20초 재생합니다.
3. **`진단 리포트 복사`** 클릭 → **`제니스 AI 열기`** 클릭 → 채팅창에 `Ctrl + V` 붙여넣기!
4. 제니스가 **"200Hz -1.5dB, 보컬 3kHz +1dB, 리미터 -1.0dBTP"**처럼 딱 짚어 주면 그대로 적용하고 **`A/B 바이패스`**로 비교합니다.

---

## 6. 자주 묻는 질문 (FAQ)

- **Q. 소리가 끊기거나 바뀔까요?**  
  아니요. `Input/Output Trim`이 `0.0 dB`일 때는 **100% 무손실 원본 통과(Passthrough)**라 소리를 전혀 망가뜨리지 않습니다.
- **Q. 라이선스 키가 필요한가요?**  
  아니요! 복잡한 시리얼 키 서버 없이 **`Setup.exe`를 내려받아 설치하면 바로 실행**됩니다. 생성·심화 작업은 플러그인 안 **`AI Sound Lab` / 지존** 기존 계정과 크레딧으로 자연스럽게 연결됩니다.
- **Q. `SONAR X3` 스캔했는데 안 보여요.**  
  ① 내 소나가 `32비트(x86)`인지 `64비트(x64)`인지 확인해 주세요. (`x86`이면 `ZenithAI-v2.0.0-Windows-x86-Legacy` 안의 32비트 VST3를 `C:\Program Files (x86)\Common Files\VST3\`에 넣으시면 됩니다.)  
  ② `X3b` 이상 업데이트 버전이면 프로젝트 저장·재로딩까지 안정적입니다.
- **Q. GitHub 빌드가 실패했어요.**  
  `.github` 숨김 폴더가 통째로 안 올라갔을 가능성이 99%입니다. `Actions` 탭이 비어 있으면 `.github/workflows/build-windows-vst3.yml` 경로가 있는지 확인해 주세요.
