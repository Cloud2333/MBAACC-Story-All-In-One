<div align="center">

# MBAACC Story All-in-One

### `VER. Your Lie in a Chinese Patch`

**Steam판 *MELTY BLOOD Actress Again Current Code*용 올인원 스토리 통합 · 실시간 5개 언어(`JP` / `EN` / `ZH` / `KO` / `RU`) 및 확장 대전 모드 패치**

[English](README.md) | [简体中文](README.zh-CN.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Русский](README.ru.md)

</div>

> [!NOTE]
> **100% AI 개인 프로젝트 안내:** 본 프로젝트는 커뮤니티 프로젝트가 아닌 개인 프로젝트이며, 코드와 번역을 포함한 모든 요소가 100% AI로 제작되었습니다. AI 제작물에 거부감이 있으신 분은 그대로 지나가 주세요. 어차피 아무것도 모르는 사람들은 AI 쓰레기라고만 할 테니, 그런 분들은 처음부터 꺼져 달라고 못 박아 두는 편이 훨씬 편해서 굳이 이 안내문을 적어 둡니다.

<div align="center">

![MBAACC Story All-in-One — 메인 메뉴 및 스토리 허브](docs/images/menu_story_hub.jpg)

</div>

---

## 프로젝트 소개

**MBAACC Story All-in-One (`VER. Your Lie in a Chinese Patch`)** 는 Steam판 *MELTY BLOOD Actress Again Current Code*용 비파괴 `dinput8.dll` 외장 패치입니다.

중국어 패치로 출발했지만 이제는 기존 폴더 이름(`MBAACC_CN/`)을 훨씬 뛰어넘는 통합 확장팩이 되었습니다. Steam 원본 실행 파일이나 `.p` 아카이브를 일절 수정하지 않고 초대 비주얼 노벨, *Re-ACT*, *Act Cadenza Ver.B*, PS2 *Actress Again* 보스 러시, MBAACC 아케이드, 공식 드라마 CD & *뒷골목 라디오*, *Heroine12: 뒷골목 사츠키 — 히로인 12궁편*까지 **시리즈 전체 스토리를 인게임 `STORY` 메뉴에 통합**했으며, **재시작 없는 실시간 5개 언어 전환(`일본어` / `영어` / `간체 중국어` / `한국어` / `러시아어`, 첫 실행 기본값: 일본어)**, 테두리 없는 창 모드, 그리고 추가 대전 모드를 함께 제공합니다.

> **실행 폴더명이 여전히 `MBAACC_CN/`인 이유:** 기존 설치 환경과 플레이어 세이브(`MBAACC_CN/Saves/`)의 호환성을 유지하기 위함입니다.

---

## 스크린샷

### 옵션 — 실시간 5개 언어 전환 & 테두리 없는 창 (`JP` / `EN` / `ZH` / `KO` / `RU`)
![](docs/images/options_5lang.jpg)

### 아케이드 에디션

#### Re-ACT / Act Cadenza Ver.B / AA Boss Rush (`ZH` / `KO` / `RU`)
![](docs/images/arcade_editions.jpg)

#### Actress Again 보스 러시 (`JP` / `EN` / `ZH` / `KO` / `RU`)
![](docs/images/arcade_boss_rush.jpg)

### 스토리 & 엑스트라 모드

#### MELTY BLOOD 스토리 — 초대 비주얼 노벨 (`JP` / `EN` / `ZH` / `KO` / `RU`)
![](docs/images/story_vn.jpg)

#### 드라마 CD (`JP` / `EN` / `ZH` / `KO` / `RU`)
![](docs/images/story_drama.jpg)

#### 뒷골목 라디오 (`JP` / `EN` / `ZH` / `KO` / `RU`)
![](docs/images/story_radio.jpg)

#### Heroine12: 뒷골목 사츠키 — 히로인 12궁편 (`JP` / `EN` / `ZH` / `KO` / `RU`)
![](docs/images/story_heroine12.jpg)

### 대전 & 서바이벌 모드

#### 2v2 태그 배틀 · 2v2 팀 배틀 & 히든 보스 대결
![](docs/images/modes_battle.jpg)

#### 서바이벌 모드
![](docs/images/modes_survival.jpg)

### 5개 언어 로컬라이즈 CG & 타이틀 카드 비교 (`JP` / `EN` / `ZH` / `KO` / `RU`)

#### 초대 VN — 로컬라이즈 배경 및 챕터 카드
![](docs/images/cg_vn_localized.jpg)

#### Heroine12 — 로컬라이즈 캐릭터 CG 및 엔드 카드
![](docs/images/cg_heroine12_localized.jpg)

---

## 수록 내용

### 1. 실시간 5개 언어 전환 및 화면 편의 기능
- **5개 언어 즉시 전환 (`JP` / `EN` / `ZH` / `KO` / `RU`)**: `OPTIONS → SELECT LANGUAGE`에서 재시작 없이 즉시 전환됩니다. 설정은 `System\_App.ini`에 저장되며(`Language=0` 일본어, `1` 영어, `2` 간체 중국어, `3` 한국어, `4` 러시아어), **첫 실행 기본 언어는 일본어**입니다. 원작 일본어 음성은 그대로 유지됩니다.
- **테두리 없는 창 모드**: `OPTIONS → SCREEN MODE`에서 `BORDERLESS` 선택 후 `CHANGE SCREEN` 적용, 또는 `Alt+Enter`로 전환할 수 있습니다.

### 2. `STORY` 메뉴 7대 모드
1. **MELTY BLOOD 스토리 (초대 비주얼 노벨 + Re-ACT 스토리)** — 전 59장, 6,728개 노드, 배드 엔딩 20종, 엔딩 8종, 인게임 전투 29전 수록. 수동 20 + 자동 2 세이브, 기독 스킵, 백로그, 자동 진행 및 로컬라이즈 CG 지원.
2. **MELTY BLOOD Re-ACT 아케이드** — 전 19루트 및 5개 언어 자막이 동기화된 음성 엔딩 18종.
3. **MELTY BLOOD Act Cadenza Ver.B 아케이드** — 전 26루트, EX 보스(`damien`, `g_chaos`), 추가 스테이지 17종, 원작 BGM 및 OP 영상 수록.
4. **Actress Again 보스 러시** — PS2 보스 러시(2루트 / 8연전 + 히든 도전자 아키타입: 어스), 5개 언어 컷신 및 진행도 저장 지원.
5. **MBAACC 오리지널 아케이드** — Steam 원판 일본어·영어를 유지하며 간체 중국어·한국어·러시아어 스크립트, 커맨드 리스트, 비트맵 폰트 제공.
6. **드라마 CD & 뒷골목 라디오** — 공식 드라마 CD 2편(*뒷골목 피라미드 나이트* 10트랙, *물속의 숙녀들* 9트랙)과 HD 소스 *뒷골목 라디오* 영상 2편(5개 언어 자막 및 댓글 지원, MP4 재생에는 Windows 미디어 기능 팩 필요).
7. **Heroine12: 뒷골목 사츠키 — 히로인 12궁편** — 전 13화, 5개 언어 대사 및 로컬라이즈 일러스트, RPG 배틀, 예고편 자막, 백로그 및 세이브 지원.

### 3. 추가 대전 및 아케이드 모드
- **서바이벌 모드 (Survival Mode)**: PS2 규칙 1라운드 연전 모드(HP/서킷 계승, 결과 화면, 로컬 TOP 10 랭킹).
- **2v2 태그 배틀 (Tag Battle)**: 교대 키 설정, 파트너 HUD, 로컬 리플레이를 지원하는 2v2 교대 대전.
- **2v2 팀 배틀 (Team Battle)**: 4인 동시 2v2 대전, 5개 언어 496종 팀 콤보명 및 로컬 리플레이 지원.
- **이클립스 스타일 & 플레이어블 거대 보스 3종**: 로컬 VS·태그·팀 모드에서 Eclipse(`E`) 스타일과 **G-아키하**, **블랙 G666**, **오시리스의 모래** 플레이 가능.
- **3작품 통합 VS 승리 대사 · 역대 배틀 전 특수 연출 · 확장 캐릭터 선택 BGM**: MBAACC / MBAC Ver.B / Re-ACT 통합 승리 대사, 19종 특수 인트로 및 6곡 랜덤 캐릭터 선택 BGM 수록.

---

## 설치 방법 (플레이어용)

플레이에는 Python이나 Visual Studio가 **필요하지 않습니다**.

1. [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases)에서 최신 **`MBAACC_CN_Steam.zip`** 을 다운로드합니다.
2. 게임을 완전히 종료한 뒤 Steam에서 게임 우클릭 → **관리 → 로컬 파일 보기**로 `MBAA.exe` 폴더를 엽니다.
3. **최초 설치**: 기존 타사 `dinput8.dll`이 있다면 게임 폴더 외부로 백업하세요.
4. **구버전 업그레이드**: 기존 `dinput8.dll`과 `MBAACC_CN` 폴더 전체를 외부로 백업하되, **안의 `Saves` 폴더는 반드시 보관하세요.**
5. `MBAACC_CN_Steam.zip`의 압축을 `MBAA.exe`와 같은 폴더에 바로 풉니다.
6. 업그레이드 시 백업한 `Saves` 폴더를 `MBAACC_CN\Saves`로 복원한 뒤 Steam에서 정상 실행합니다(첫 실행 기본 언어는 일본어이며 `OPTION → SELECT LANGUAGE`에서 한국어로 즉시 전환 가능).

- **세이브 및 제거**: 세이브는 `MBAACC_CN\Saves\`에 저장되며, 게임 종료 후 `dinput8.dll`(필요 시 `MBAACC_CN\`)만 제거하면 즉시 원판으로 복원됩니다.

---

## 저작권 및 면책 조항

- *MELTY BLOOD*, *월희* 및 모든 관련 저작권은 **TYPE-MOON / French-Bread / Ecole / Watanabe Seisakusho**에 있습니다. 본 프로젝트는 비공식 팬 모드이며 정품 Steam 버전을 지원해 주세요.
- 서드파티 오픈소스 및 동봉 폰트(`source/fonts/` 내 `*-OFL.txt` 참조): [nlohmann/json](https://github.com/nlohmann/json) (MIT), [stb_vorbis](https://github.com/nothings/stb) (Public Domain / MIT), SIL OFL 1.1 폰트 10종, YouSheBiaoTiHei, Noto Sans SC / Noto Serif SC.
