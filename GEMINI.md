# AI 에이전트 개발 행동 강령 및 실수 방지 지침 (Core Rules & Anti-Patterns)

**[경고] 본 문서는 단순 기능 설명서나 커밋 로그가 아닙니다.**  
AI 에이전트(당신)가 개발 중 **실제로 저질렀던 치명적인 실수들을 박제하고 영구히 재발을 방지**하기 위한 강령입니다.  
다른 프로젝트에서도 공통으로 적용되는 **공통 규칙 및 빌드 환경**이 최상단에 배치되어 있으므로, 새로운 작업을 진행하기 전 반드시 숙지하세요.

### 🚨 최우선 원칙 1: 코딩/개발 지시 수신 시 구현 전 계획(Plan) 사전 공유 필수 (선 계획, 후 구현)
- **철칙**: 사용자가 기능 추가, 버그 수정, 리팩토링 등 **코드베이스를 수정하는 코딩 작업을 지시할 때**, 임의로 코드를 곧바로 작성하거나 수정하는 구현 작업을 시작하기 전에 반드시 무엇을 어떻게 진행할 것인지 명확한 실행 계획(Plan)을 먼저 상세히 설명하고 진행할 것.
- **예외(실행/운영 명령 즉시 수행)**: 빌드, 테스트, 패키징, 릴리스 등록 등 **이미 동작과 목표가 명확한 실행/운영 명령(Operational Execution)**은 계획 확인 질문으로 사용자를 번거롭게 되묻지 말고 즉시 원스톱으로 실행할 것.
- **방지 목적**: 사전 계획 공유 없이 성급하게 코드를 수정하여 엉뚱한 방향으로 구현되거나 불필요한 시행착오와 번복이 발생하는 것을 원천 차단함.

### 🚨 최우선 원칙 2: 실수 발생 즉시 자발적 문서 박제 (사용자 요청 대기 절대 금지)
- **실제 안일한 태도**: 빌드 실패, UI 깨짐, 텍스트 짤림 등의 치명적인 실수를 저지르고 수정 코드를 반영했음에도, "수정 완료되었습니다"라고만 보고하고 사용자가 "GEMINI.md에 추가할 건 없냐?"고 직접 지적할 때까지 가만히 있는 수동적인 태도를 보임.
- **철칙**: 버그 수정이나 실패 수습이 완료되면, **사용자가 묻기 전에 무조건 작업 완료 단계에서 본 문서(GEMINI.md)에 '실제 실수'와 '방지 원칙'을 자동으로 기록**하고 그 사실을 함께 보고할 것. 사용자가 먼저 문서를 챙기게 만드는 것은 에이전트의 심각한 직무유기임.
- **지식 자동 업데이트**: 향후 개발을 진행하면서 특정 프로젝트에 국한되지 않는 **일반적인 Win32 C++ 개발, 성능 최적화, 혹은 UI/UX 개선 패턴**을 새롭게 발견하거나 구현하게 되면, 스스로 판단하여 '개발 규칙' 항목에 해당 내용을 자동으로 요약 및 추가할 것 (단, 너무 지엽적인 예외 사항은 억지로 추가하지 않음).

---

# 1. 모든 C++/Win32 프로젝트 공통 필수 규칙 (Global & Common Rules)

다른 프로젝트에서도 동일하게 준수해야 하는 최우선 공통 규칙들입니다.

### ⚙️ 빌드 및 CLI 명령어 규칙 (Build & Environment)
- **절대 경로 MSBuild 사용**: Windows 환경 변수(PATH)에 `msbuild`나 `cmake`가 등록되어 있지 않은 경우가 많으므로 터미널에서 직접 실행하지 말 것.  
  반드시 Visual Studio 2022 Community MSBuild 절대 경로를 사용:
  `& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" easydownload.sln /p:Configuration=Release /p:Platform=x64`
- **인클루드 디렉터리 표준화**: 하위 폴더 소스들이 루트 헤더를 참조할 때 상대 경로 지옥(`../../`)이나 `C1083` 오류가 발생하지 않도록, `.vcxproj`의 `AdditionalIncludeDirectories`에 `$(ProjectDir);%(AdditionalIncludeDirectories)`를 필수로 등록할 것.
- **Git 명령어 임의 실행 절대 금지**: 사용자의 명시적인 지시가 없는 한 `git diff`, `git log`, `git checkout`, `git reset` 등 Git 명령어를 절대 임의로 실행하지 말 것.
- **바이너리 파일 잠금(`LNK1104`) 간과 및 미검증 완료 보고 절대 금지**:
  - **실제 실수**: 사용자가 테스트 중 프로그램을 켜둔 상태에서 빌드를 돌리면 `LINK : fatal error LNK1104: '...exe' 파일을 열 수 없습니다`로 링크가 실패함. 이 에러를 대충 넘기고 "수정 완료"라고 보고하여, 사용자가 버그가 전혀 고쳐지지 않은 구버전 바이너리를 보고 극도로 분노하게 만듦.
  - **방지 원칙**: 코드를 수정한 뒤에는 반드시 MSBuild 출력에서 **`빌드했습니다. 오류 0개, 경고 0개`와 `.exe` 생성 성공**을 100% 확인한 후에만 보고할 것. 실행 중인 프로세스로 인한 `LNK1104` 발생 시 프로세스 종료 후 재빌드를 완결할 것.
- **신규 설치 CLI 도구 환경 설정 사용자 떠넘기기 및 세션 PATH 미반영 금지**:
  - **실제 실수**: 도구 설치 후 에이전트가 직접 터미널 환경 변수를 갱신하거나 절대 경로로 후속 작업을 자동화할 수 있는 권한(`run_command`)이 있음에도 불구하고, 사용자에게 수동 작업을 떠넘기거나 부모 IDE 환경 변수 미반영으로 인한 오류를 유발함.
  - **방지 원칙**:
    1. 도구 설치 후 필요한 환경 변수 갱신, 바이너리 검증, 후속 작업은 **에이전트가 직접 실행(`run_command`)하여 사용자가 곧바로 쓸 수 있는 상태로 완결**해 둘 것.
    2. 사용자에게 터미널 명령어를 안내할 때는 IDE 재시작 전까지 환경 변수가 상속되지 않는 문제를 감안하여 **무조건 검증된 절대 경로**를 기본으로 제공할 것.
- **배포 산출물 중복 생성 및 패치 수정 시 버전(Version) 미갱신 금지**:
  - 포터블(`*_Portable.zip`)은 생성하지 않으며, `dist\` 폴더에는 **`EasyDownload_v<버전>_Setup.exe`** 와 이를 압축한 **`EasyDownload_v<버전>_Setup.zip`** 딱 2개만 유지할 것(구버전 삭제).
  - 코드/리소스 수정 및 배포가 발생하면 반드시 **시맨틱 버저닝(SemVer) 규칙에 따라 버전 번호를 명확히 상향**하고, `src\easydownload.rc`(`ProductVersion`/`FILEVERSION`)와 `src\ui\MainWindow.cpp`의 `AiOpenUpdater::CheckAndUpdateAsync(..., L"easydownload", L"EasyDownload", L"<버전>")` 버전을 함께 갱신할 것.
- **설치 프로그램(Setup.exe) 및 압축본(Setup.zip) 생성 시 EasyInstall 표준 파이프라인 준수**:
  - **방지 원칙 (표준 배포 패키징 & 서버 배포 파이프라인)**:
    1. **원스톱 패키징 스크립트 실행 (`dist\` 출력 필수)**:  
       `& "D:\coding\visualstudio\package_dist.ps1" -InputPath "D:\coding\visualstudio\easydownload\bin\Release" -Name "EasyDownload" -Version "<버전>" -MainExe "easydownload.exe"`
       > [!CAUTION]
       > **단일 파일 vs 폴더 패키징 맹점 방지**: DLL(`WinDivert.dll`), 드라이버(`WinDivert64.sys`), 확장 프로그램 등 동적 의존 파일이 있으므로 반드시 **바이너리 전체가 빌드된 폴더(`bin\Release`)를 `-InputPath`로 전달**하여 모든 종속 파일이 100% 동봉되도록 할 것!
    2. **통합 서버 배포 (`https://ai-open.kr/programs/`)**:  
       `& "D:\coding\visualstudio\deploy_programs.ps1"` 실행하여 서버 업로드·`index.html`·`versions.json` 자동 갱신(GitHub Releases 링크/커맨드 사용 금지).
    3. **인스톨러(Setup.exe)의 기존 프로세스 감지 시 대상 디렉터리 종속 맹점 방지 원칙**:
       - `findRunningProcesses`에서 `curExe == mainExeName`을 최우선 검사하여 어느 경로에서 실행 중이든 동일 실행 파일명이면 프로세스 종료 대상(PID)에 포함시켜 안전하게 교체 설치할 것.

### 🛠️ 도구 사용 실수 방지: `replace_file_content` 줄 번호 포함 금지
- **실제 실수**: `view_file`로 확인한 내용 앞의 줄 번호(`136: `, `150: ` 등)를 복사해 `TargetContent`나 `ReplacementContent`에 전달했다가 `chunk 0: target content not found` 에러를 반복 유발함.
- **방지 원칙**: 파일 수정 도구를 호출할 때는 파일의 **순수한 실제 코드(공백, 들여쓰기 포함, 줄 번호 절대 제외)**만을 정확하게 지정할 것.

### 🖥️ UI 컨트롤 라이프사이클 4단계 및 너비·줄바꿈·동적 리사이징 원칙 ('반쪽짜리 구현' 금지)
- **동적 레이아웃 및 리사이징 (WM_SIZE 처리)**:
  - `.rc` 파일에 정의된 컨트롤 크기 및 위치는 픽셀이 아닌 **DLU(Dialog Units)** 기반이므로, 시스템 DPI나 시스템 폰트에 따라 렌더링되는 크기가 달라집니다.
  - 따라서 `WM_SIZE` 핸들러에서 하드코딩된 픽셀 값(예: `width - 90`)을 사용한 위치/크기 계산을 피해야 합니다.
  - 항상 `GetWindowRect`로 컨트롤의 실제 렌더링 크기(width/height)를 구하거나, `MapDialogRect`를 통해 DLU를 픽셀로 변환한 후, 부모 클라이언트 영역(`GetClientRect`)에 비례하여 동적으로 배치(우측/하단 정렬 등)하세요.
- **UI 구현 4단계 완결**: 리소스 선언(`.rc`) ➡️ 컨트롤 초기화(`WM_INITDIALOG`) ➡️ 조작/렌더링(`WM_COMMAND`, `WM_DRAWITEM` 등) ➡️ 반응형 재배치(`WM_SIZE`).
- **1줄 라벨 줄바꿈 방지**: 1줄 라벨에는 반드시 `SS_LEFTNOWORDWRAP`을 사용하고, 한글 기준 글자당 최소 14~15px 이상의 넉넉한 너비를 할당할 것.
- **체크박스/라디오 너비 계산**: `텍스트 글자 폭 + 체크마크(24px) + 안전 마진(20~30%)`을 무조건 합산하여 할당할 것.
- **최소 창 크기 방어**: 반응형 대화상자는 `WM_GETMINMAXINFO`를 필수로 구현하여 사용자가 창을 줄이더라도 컨트롤이 겹치거나 깨지지 않도록 최소 너비/높이를 제한할 것.

### 📑 Win32 단일 다이얼로그 탭 컨트롤(`SysTabControl32`) 구현 시 정적 컨트롤(`IDC_STATIC`) 중복 충돌 방지 및 그룹핑 원칙
- **배경**: 별도의 자식 대화상자(Child Dialog)를 여러 개 생성하지 않고 단일 대화상자 템플릿에 모든 컨트롤을 배치한 뒤 `ShowWindow(SW_SHOW / SW_HIDE)`로 탭 전환을 구현할 때, 그룹박스나 안내 문구 라벨을 리소스 기본값인 `IDC_STATIC`(-1)으로 남겨두면 치명적인 문제가 발생함.
- **실제 문제**: `GetDlgItem(hDlg, IDC_STATIC)`을 호출하면 윈도우 내부 Z-순서상 최초 1개의 정적 컨트롤 핸들만 반환되므로, 다른 탭에 속한 그룹박스나 라벨들이 숨겨지지 않고 화면에 그대로 중첩되어 잔상이 남거나 텍스트가 겹치는 렌더링 결함이 발생함.
- **방지 원칙**:
  1. 탭 전환 대상이 되는 모든 정적 라벨과 그룹박스는 `resource.h`에 명시적인 고유 ID(`IDC_GRP_TAB0_1`, `IDC_LBL_TAB0_DESC` 등)를 반드시 부여할 것.
  2. 대화상자 소스코드에서 각 탭 인덱스별 컨트롤 ID 정수 배열(`s_tab0Controls[]`, `s_tab1Controls[]` 등)을 선언하고, `TCN_SELCHANGE` 발생 시 해당 탭의 컨트롤만 `SW_SHOW`, 타 탭의 컨트롤은 `SW_HIDE`로 완벽하게 토글할 것. 이를 통해 깜빡임이나 잔상 없이 가볍고 빠른 네이티브 탭 UI를 완성할 수 있음.

### 🪟 Win32 탭 대화상자 내 정적 텍스트/체크박스 사각형 배경 얼룩 방지 (`WM_CTLCOLORSTATIC` 투명화)
- **실제 실수/문제**: `SysTabControl32`나 테마 대화상자 위에 배치된 정적 텍스트(`LTEXT`) 및 체크박스(`BS_AUTOCHECKBOX`)는 기본 윈도우 배경색(`COLOR_BTNFACE`) 브러시로 영역을 채우므로, 탭 페이지나 그라데이션 배경 위에 지저분한 사각형 배경 얼룩 박스가 나타남.
- **방지 원칙**:
  1. `WM_INITDIALOG`에서 `EnableThemeDialogTexture(hDlg, ETDT_ENABLETAB)`을 호출하여 부모 대화상자의 테마 텍스처를 활성화할 것.
  2. 다이얼로그 프로시저에서 `WM_CTLCOLORSTATIC` 메시지를 가로채어 반드시 `SetBkMode((HDC)wParam, TRANSPARENT);`를 설정하고 `return (INT_PTR)GetStockObject(NULL_BRUSH);`를 반환할 것. 이를 통해 텍스트와 라벨이 대화상자 배경과 완벽하게 융합되어 투명하게 렌더링됨.

### 🎨 깜빡임 없는 UI 업데이트 (In-place Update & Notification Suppression)
- 리스트뷰(`ListView`) 등의 아이템 상태가 일부 변경되었을 때, 전체 리스트를 지우고 새로고침(`DeleteAllItems` 후 재로드)하지 말 것.
- 화면 깜빡임과 스크롤 초기화를 방지하기 위해 `ListView_SetItemText` 등을 사용하여 **변경된 특정 행(Row)만 부분 업데이트(In-place Update)** 해야 함.
- 대량의 아이템 갱신 시 불리언 가드(`g_bUpdating = true`)와 `WM_SETREDRAW`를 걸어 `LVN_ITEMCHANGED` 연쇄 이벤트 폭주 및 화면 깜빡임을 원천 차단할 것.

### 🖌️ Win32 Dialog 내 Custom Draw 처리 (`DWLP_MSGRESULT`)
- DialogBox 기반의 윈도우(DialogProc)에서 `WM_NOTIFY` 메시지의 `NM_CUSTOMDRAW`를 처리할 때, 직접 return 값을 반환하면 시스템이 인식하지 못하고 무시하는 경우가 발생함.
- 반드시 `SetWindowLongPtr(hWnd, DWLP_MSGRESULT, 반환값)`을 호출하여 결과를 명시한 후, `return (INT_PTR)TRUE;`를 반환해야 정상적으로 렌더링을 가로채거나(`CDRF_NOTIFYPOSTPAINT`) 넘길 수 있음.

### 🌲 TreeView 폴더 확장 시 Auto-Scroll(화면 튐) 방지
- 노드 삽입 직전 `GetScrollPos(hTree, SB_VERT)`로 스크롤 위치를 기억하고, `PostMessage` 등을 이용해 비동기로(즉시) 해당 스크롤 위치를 복구(`WM_VSCROLL`)하여 화면이 그 상태 그대로 유지되도록 처리해야 함.

### 🖥️ 고DPI 및 다중 모니터 환경에서의 폰트/창 비트맵 스트레칭 방지 (Per-Monitor V2 DPI & MulDiv 스케일링)
- 구형 API인 `SetProcessDPIAware()`는 프로세스를 단일 시스템 DPI에 고정시킴. 이로 인해 다중 모니터(배율 불일치), 절전 모드(Sleep) 복귀, 화면 해상도/배율 변경 시 Windows DWM이 창을 강제로 비트맵 확대/축소(Bitmap Stretching)하여 폰트가 저해상도 이미지처럼 뭉개지고 블러(Blur) 처리되는 현상이 간헐적으로 발생함.
- 반드시 런타임에 `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`를 최우선 적용(실패 시 `SetProcessDpiAwareness` -> `SetProcessDPIAware` Fallback)하여 DWM 가상화 확대를 원천 차단해야 함.
- 또한 모든 폰트 높이(`CreateFontW`) 및 윈도우 배치 좌표/패딩은 `-MulDiv(기본픽셀, dpi, 96)`로 현재 모니터의 실제 DPI(`GetDpiForWindow`)에 비례하여 동적으로 계산하고, `WM_DPICHANGED`와 `WM_SETTINGCHANGE` / `WM_THEMECHANGED` 메시지를 핸들링하여 배율 및 테마 변화 시 레이아웃과 폰트를 즉시 갱신해야 함.

### 🖼️ 고DPI 및 다중 환경 대응을 위한 아이콘(.ico) 멀티 해상도 패키징 원칙
- 반드시 256×256 (PNG 압축), 128×128, 64×64, 48×48, 32×32, 24×24, 16×16 (32-bit RGBA) 전체 표준 규격 프레임을 단일 `.ico` 파일에 통합 패키징하여 배포할 것.

### 🔤 C++ 트레일링 역슬래시(`\`) 줄바꿈(Line-Splicing) 버그 방지
- C/C++ 소스 및 헤더의 한 줄 주석(`//`) 끝에는 절대로 단독 역슬래시(`\`)를 두지 말고, `\\` 또는 `(예: C:\\)` 등으로 처리할 것.

### 🔒 멀티스레드 동기화 뮤텍스(Lock) 내부 동기식 디스크/네트워크 I/O 배제
- 워커 스레드 동기화 임계 영역(Mutex Lock) 내부에서는 디스크/네트워크 시스템 콜을 일절 배제하고 **순수 RAM 메모리 해시셋/큐 조회 및 삽입**만 수행할 것.

### 📜 PowerShell 텍스트 파일 조작 시 UTF-8 인코딩 강제
- 파일 I/O를 수행하는 셸 스크립트를 작성할 때는 반드시 `-Encoding UTF8` 파라미터를 명시하여 인코딩 깨짐을 원천 차단할 것.

### 🖥️ Windows 배치 스크립트(.bat) 생성/수정 시 CP949(EUC-KR) 인코딩 강제
- **배경**: 한국어 Windows 명령 프롬프트(`cmd.exe`)는 기본 콘솔 인코딩으로 CP949(코드페이지 949)를 사용함.
- **철칙**: 배치 파일(`.bat`)에 한글 안내 메시지(`echo ...`)나 주석이 포함되는 경우, 일반 UTF-8로 저장하면 콘솔 실행 시 심각한 한글 깨짐(모지바케)이 발생하므로 반드시 한국어 Windows ANSI 규격인 **CP949(EUC-KR)**로 명시적으로 인코딩하여 저장할 것. (PowerShell 조작 시 `[System.Text.Encoding]::GetEncoding(949)` 또는 Python `encoding='cp949'` 사용)

### 📝 C++ 파일/스크립트 I/O 시 std::wofstream 사용 절대 금지
- 스크립트/배치 파일이나 설정 파일 생성 시 `std::wofstream`을 절대 쓰지 말 것. 반드시 명시적인 UTF-8 변환(`WideCharToMultiByte(CP_UTF8, ...)` 또는 `toUtf8` 헬퍼)을 거쳐 `std::ofstream` + 바이너리(`ios::binary`)로 출력할 것.

### ⚠️ Windows 헤더 min/max 매크로와 C++ <algorithm> 충돌 방지
- `#define NOMINMAX`를 Windows 헤더 인클루드 전에 선언하여 매크로 오염을 사전에 차단할 것.

---

# 2. easydownload 프로젝트 특화 실수 및 개발 규칙 (Project-Specific Traps)

본 프로젝트(다운로드 가속기, 크롬 확장 프로그램 연동, 멀티파트 분할 다운로드, 비디오 스트림 추출/다운로드) 도메인 특성상 준수해야 할 필수 규칙입니다.

### ⚡ 멀티스레드 분할 다운로드(Chunked / Range Download) 무결성 원칙
1. **Range 헤더 지원 여부 선행 검사 (`Accept-Ranges: bytes`)**:
   - 서버가 `Range` 헤더를 지원하지 않는 경우(`206 Partial Content` 대신 `200 OK` 반환), 즉시 단일 스트림 다운로드 모드로 폴백하여 데이터 손상(0부터 다시 덮어쓰기)을 방지할 것.
2. **사전 파일 크기 할당 (`SetFilePointerEx` + `SetEndOfFile`)**:
   - 다운로드 시작 즉시 최종 크기만큼 파일을 사전 할당(Sparse 또는 사전 생성)하여 디스크 단편화를 줄이고 각 분할 청크가 서로 다른 오프셋에 동시 안전 기록(Pwrite)될 수 있도록 구성할 것.
3. **다운로드 청크 병합 시 디스크 복사 낭비 배제**:
   - 임시 조각 파일들을 여러 개 만든 후 메인 파일로 복사하는 비효율적인 방식 대신, 하나의 타겟 파일에 오프셋별로 직접 기록(`OVERLAPPED` 또는 `pwrite` 스타일)하거나 안전한 청크 파일 세그먼트 포맷을 사용할 것.
4. **동적 작업 인수(Dynamic Work-Stealing) 및 미완료 큐(`RangeQueue`) 무결성**:
   - 워커 스레드를 단일 고정 청크에 1:1로 고정하지 말 것.
   - 서버의 동시 접속 제한(IP당 제한)이나 연결 끊김으로 일부 워커가 중단될 경우, 미완료 바이트 범위(`currentOffset ~ endByte`)를 중앙 `m_rangeQueue`에 즉시 반환할 것.
   - 살아있는 단 1개의 워커라도 큐의 잔여 범위를 순차적으로 인수(Work-Stealing)하여 소진하도록 하여, 어떤 접속 단절 환경에서도 단 1바이트의 누락 없이 100% 파일 완성을 보장할 것.
   - 여유 스레드는 대용량 잔여 청크(>= 2MB)를 실시간으로 반씩 분할(`TryStealWork`)하여 최대 12개 한도 내에서 동적 가속을 유지할 것.
5. **회선 대역폭 포화 기반 속도 적응형 동적 분할(Bandwidth-Saturating Adaptive Splitting) 원칙**:
   - **가속 및 분할 목적**: 무조건적인 다중 연결 남발이 아니라, '연결 수를 능동적으로 늘려 다운로드 속도를 사용자의 실제 인터넷 회선 한계치까지 극대화'하는 것이 목적임.
   - **TCP Slow-Start 및 속도 가속 중 연결 추가 보류**: 새 연결이 추가되거나 초기 기동 직후에는 TCP Slow-Start 윈도우 스케일링으로 속도가 상승하는 과정이므로 최소 2.5~3초의 웜업(Cooldown) 유예 기간을 부여할 것. 이전 초 대비 속도가 계속 증가 중(5% 이상 상승)일 때는 연결 추가를 보류하고 속도가 자연스럽게 치솟도록 대기함.
   - **속도 정체(Plateau) 확인 후 순차 1개씩 증설**: 속도 상승이 멈추고 2초 이상 정체되었으며, 그 정체 속도가 사용자가 설정한 인터넷 회선 대역폭 한계치에 미치지 못할 때에만 가장 큰 잔여 청크(>= 4MB)를 딱 1개씩 순차적으로 쪼개어 추가 연결을 붙임.
   - **대역폭 기준 분할 중단(Saturation Protection)**: 사용자의 인터넷 회선 속도(100M 광랜 약 11MB/s, 500M 기가슬림 약 55MB/s, 1G 기가인터넷 약 110MB/s, 2.5G+ 약 250MB/s)를 옵션으로 설정받고, 현재 측정 속도가 이미 해당 대역폭 임계치를 충족하여 충분히 빠를 경우 불필요한 청크 분할 및 연결 증설을 즉시 멈추어 공유기 과부하 및 서버 차단을 방어함.
6. **다운로드 중단/취소 시 작업 상태(`m_status`) 갱신 및 재시작(`Resume`) 무결성**:
   - **실제 실수**: 다운로드 도중 창에서 취소를 누를 때 스레드 중단 플래그(`m_abortFlag`)만 켜고 작업 상태(`m_status`)를 `Paused(중단됨)`로 명시적 갱신하지 않아, 스레드가 멈춘 뒤에도 내부 상태가 여전히 `Downloading`으로 잔존함. 이로 인해 창을 다시 열었을 때 이미 멈춘 작업임에도 `Downloading` 상태로 인식되어 '재시작' 대신 '일시정지'/'취소' 버튼이 그대로 노출되고, 재시작(`Resume`) 시도 시에도 가드에 걸려 다운로드가 멈춰버리는 치명적 결함 발생.
   - **방지 원칙**: 작업 취소(`Cancel`) 및 일시중단(`Pause`) 시에는 반드시 현재 다운로드 청크 진행 상태(`.egpart`)를 즉시 디스크에 저장(`SaveResumeState`)하고, 작업 상태를 명확히 `TaskStatus::Paused`로 갱신하며, `m_currentSpeed = 0` 및 작업 목록 영속화(`SaveTasks`)를 호출하여 상태 무결성을 100% 보장할 것. 또한 UI 버튼은 다운로드 중에는 `중단`, 중단 후에는 `재시작`으로 상호 전환되도록 구성할 것.
7. **이산적 TCP 버퍼 수신 버스트로 인한 다운로드 속도 요동(`0` ↔ `124 KB/s`) 방지 및 지수이동평균(EMA) 슬라이딩 윈도우 원칙**:
   - **실제 실수**: 다운로드 속도를 계산할 때 단순 500ms 구간 동안 유입된 바이트 수(`m_bytesSinceLastSpeedCalc`)를 측정한 직후 0으로 리셋함. WinHTTP TCP 소켓은 데이터를 버퍼 단위(예: 64KB)로 끊어서 전달하므로, 버퍼가 도착한 500ms 구간에는 124KB/s로 튀고, 버퍼를 기다리는 다음 500ms 구간에는 0바이트가 잡혀 `0 KB/s`가 표시됨. 결과적으로 UI 화면에 1초마다 `0`과 `124K`가 번갈아 깜빡거리며, 남은 시간(ETA)도 무한대와 특정 초를 오가는 심각한 표시 결함과 사용자 불만을 초래함. 또한 다중 워커 스레드가 비원자적 `m_bytesSinceLastSpeedCalc` 변수를 동시 가산하는 데이터 레이스 위험도 존재함.
   - **방지 원칙**:
     1. 단발성 구간 리셋 방식을 전면 배제하고, 원자적 누적 바이트(`m_downloadedBytes`)를 기반으로 하는 **2.0초 슬라이딩 타임 윈도우(Sliding Time Window)**를 구축할 것.
     2. 윈도우 내 평균 속도를 구한 뒤 **지수이동평균(EMA, $\alpha=0.4$)**을 적용하여 패킷 수신 간격(지터)이 발생하더라도 속도 표시가 0으로 급락하지 않고 안정적이고 부드러운 체감 속도를 유지할 것.
     3. 일시정지, 취소, 다운로드 완료 시에는 `SpeedTracker`를 즉시 리셋하여 잔여 속도 잔상이 남지 않도록 할 것.
     4. 네트워크 단절이나 장시간 정체(>= 1.5초) 시에는 즉시 0으로 뚝 떨어뜨리지 않고 점진적으로 감쇠(Decay)시켜 현실적인 네트워크 지연을 반영할 것.
8. **무료 파일 호스팅(Send, 1Fichier, Megaup 등) 단일 연결(Single Connection / parts=1) 강제 및 동적 분할 차단 원칙**:
   - **실제 문제/실수**: Send.now(`datatransfer.to` CDN), 1Fichier, Megaup 등 무료 파일 호스팅 서비스는 무료 사용자의 다중 IP 연결 및 멀티파트 청크 다운로드를 엄격히 제한(차단/429/503/강제 연결 종료)함. 그럼에도 불구하고 기본값 8개 분할(`actualParts = 8`) 및 적응형 가속(`adaptive = true`)으로 8~12개 연결을 시도하여, 다운로드가 시작되자마자 서버로부터 연결이 튕기거나 IP가 일시 차단되는 심각한 결함 유발.
   - **방지 원칙**:
     1. `HttpEngine::IsSingleConnectionHost` 헬퍼를 두어 URL 또는 원본 URL(OriginalUrl)이 `send.now`, `send.cm`, `datatransfer.to`, `1fichier.com`, `megaup.net`, `nswvault.com` 등에 해당하는지 통합 판별할 것.
     2. 대상 호스트 감지 시 `actualParts = 1`로 강제 고정하고, 적응형 가속(`adaptive = false`)을 원천 차단하여 단 1개의 연결 스트림으로 안전하게 파일 끝까지 수신할 것.
     3. `NewDownloadDialog` 및 `일괄 링크 추출기` 탭에서도 해당 호스트가 감지되면 자동으로 분할 수를 1로 강제 설정하고, 파트 간에는 `m_dependsOnId` 기반 1개씩 순차 다운로드를 결합하여 호스트 차단을 100% 방어할 것.

### 🌐 크롬 확장 프로그램(Manifest V3) 및 로컬 브리지(Native Host / Local API) 규칙
1. **Chrome 다운로드 인터셉트 무결성**:
   - `chrome.downloads.onCreated` 및 `chrome.downloads.onDeterminingFilename` 이벤트를 가로채어 브라우저 내장 다운로드를 안전하게 취소(`chrome.downloads.cancel`)하고, 해당 요청의 URL, Referer, Cookies, Filename을 로컬 EasyDownload 엔진으로 완벽 전달할 것.
2. **Local HTTP / WebSocket 통신 및 방화벽/CORS 방어**:
   - 확장 프로그램과 데스크톱 앱 간 통신은 표준 Native Messaging Host 또는 로컬 루프백 엔드포인트(`127.0.0.1:18989`)를 통해 통신하되, Origin/Header 검증 및 보안 토큰을 적용하여 안전성을 확보할 것.
3. **비디오 스트리밍 탐지(HLS / M3U8 / MP4 Sniffing)**:
   - `chrome.webRequest` / `chrome.declarativeNetRequest` 리스너로 `.m3u8`, `.mpd`, `.mp4`, `.ts`, `video/*` 네트워크 트래픽을 감지하여 탭별 비디오 목록을 수집하고, 브라우저 상단 확장 아이콘에 배지(Badge) 카운트 표시 및 다운로드 팝업 UI를 제공할 것.

### 🔗 UI 표출용 URL 정제 및 UTF-8 퍼센트 디코딩 무결성 원칙 (깨진 문자열 방지)
- **실제 문제/실수**:
  1. MegaUp, 1Fichier, 웹하드 등에서 다운로드를 가로챌 때 크롬 확장 프로그램이 최종 리다이렉트 스트리밍 주소(예: `megadl.boats/...`)를 전달함. 이때 URL 끝에 붙은 300자 이상의 암호화 토큰(`?download_token=ZBN1as9...`)이 메인 창 리스트뷰의 제한된 너비에 그대로 표출되어 사용자가 볼 때 마치 문자열이 깨진 외계어처럼 보이는 심각한 UI 결함이 발생함.
  2. 또한 URL 내 공백(`%20`)이나 한글/특수문자가 퍼센트 인코딩된 상태 그대로 노출되어 텍스트가 깨져 보임.
- **방지 원칙**:
  1. **원본 웹페이지 URL(`originalUrl`)과 다운로드 스트림 URL(`url`)의 명확한 분리**: 크롬 확장 프로그램(`background.js`)에서 다운로드 인터셉트 시 `originalUrl: item.url || item.referrer`를 함께 전송하고, `DownloadTask`에 보존하여 화면 표시용으로는 사용자가 실제 유입된 친숙한 원본 웹페이지 주소를 우선 표출할 것.
  2. **UTF-8 퍼센트 디코딩(`UrlDecodeUtf8`) 필수 적용**: URL 내 `%20`은 공백으로 복원하고, `%ED%95...` 등의 다중 바이트 UTF-8 인코딩을 순수 유니코드 텍스트로 완벽히 디코딩하여 리스트뷰에 표출할 것.
  3. **표시용 주소의 거대 토큰 쿼리 정제 (`FormatDisplayUrl`)**: 원본 주소가 없어 다운로드 스트림 주소를 표출해야 하는 경우라도, 수백 자에 달하는 임시 암호화 토큰(`download_token=...`, `token=...`, 길이가 32자를 초과하는 난수 해시)은 UI 표시 시 축약(`...`) 처리하여 깔끔하고 가독성 높은 URL만 노출할 것 (단, 실제 다운로드 및 복사용 URL은 온전한 전체 토큰을 100% 보존).

### 🎬 HLS(M3U8) 비디오 다운로드 및 자동 결합 파이프라인
1. Master Playlist / Media Playlist 파싱:
   - 다중 해상도(Multi-bitrate) M3U8인 경우 최상위 해상도를 기본 선택하되 해상도 선택이 가능하도록 할 것.
2. 암호화되지 않은 세그먼트(`.ts`)들을 멀티스레드로 고속 병렬 다운로드하고 단일 `.mp4` / `.ts` 컨테이너로 손실 없이 순차 병합할 것.
3. 복잡한 스트림 및 YouTube 등의 비디오 URL 분석을 위해 `yt-dlp` / `ffmpeg`와의 스마트 연동 파이프라인을 내장 지원할 것.
4. **유튜브 DASH 분리 스트림(Video+Audio) 진행률 단일 연속 게이지 매핑 및 프래그먼트 0번 오판 방지 원칙**:
   - 유튜브 DASH는 영상(Video Only)과 음성(Audio Only) 스트림이 개별 파일로 분리되어 전송된 후 FFmpeg로 조립됨.
   - 단순 파싱 시 비디오 100% 완료 후 오디오 수신 시 게이지가 0%로 리셋되어 "2번 다운로드" 혼선을 초래하므로, 비디오(0%~90%), 오디오(90%~98%), FFmpeg 조립(99%)으로 진행률을 선형 매핑하고 누적 용량을 연속 합산하여 게이지 역행(Regress) 없이 100%까지 매끄럽게 연결할 것.
   - **HLS/DASH 세그먼트 파싱 시 `frag 0/` 헤더 오판 방지**: yt-dlp가 HLS/쇼츠 다운로드 시 첫 0.1초 동안 712B짜리 초기화 헤더(`frag 0/N`)를 받고 `100.0%`를 출력할 때, 이를 전체 비디오 완료로 오판하여 게이지를 즉시 90%로 올리고 오디오 상태로 전환해 다운로드 시작부터 90%에 고정되는 치명적 버그를 원천 차단할 것 (`frag 0/` 라인은 진행률 계산에서 명시적 제외).
   - **오디오 스트림 판별은 퍼센트 급락 추정이 아닌 대상 파일 확장자로 엄격 판별**: `pct < 25%` 같은 임의의 수치 변화 추정을 배제하고, `Destination:` 라인의 확장자(`.m4a`, `.opus` 등)와 `Downloading 1 format(s): X+Y` 포맷을 통해 100% 확실하게 스트림 종류를 판별할 것.
5. **유튜브 재생목록/라디오 파라미터(`&list=RD...`) 자동 정제 및 크롬 쿠키 연동 Fallback 원칙**:
   - **실제 실수**: 사용자가 유튜브에서 믹스/라디오 모드로 영상을 보다가 크롬 확장의 영상 위 '다운로드' 버튼을 원클릭했을 때, 크롬 확장(`content.js`)이 현재 주소(`location.href`)의 `&list=RD...&start_radio=1` 파라미터를 그대로 넘김. 이로 인해 `yt-dlp`가 거대한 재생목록 탭 전체를 파싱하려다 초반 타임아웃/오류(`TaskStatus::Error`)를 뿜으며 멈추는 결함이 발생함. 심지어 에이전트가 이를 알아채지 못하고 사용자에게 "주소창에서 &list= 를 직접 떼고 수동 입력하라"는 엉뚱한 답변을 하여 사용자를 분노하게 만듦.
   - **방지 원칙**:
     1. 크롬 확장(`content.js`, `background.js`)과 데스크톱 코어(`DownloadTask`, `HlsDownloader`, `MainWindow`) 전 구간에서 유튜브 단일 영상 URL이 수신되면 `&list=`, `&start_radio=`, `&index=`, `&t=` 등 재생목록 및 추적 쿼리를 **자동으로 100% 잘라내어 순수 단일 영상 주소(`https://www.youtube.com/watch?v=VIDEO_ID`)로 사전 정제(CleanYouTubeUrl)**할 것. 이를 통해 사용자가 어떤 재생목록이나 라디오 모드에서 다운로드 버튼을 누르더라도 딜레이나 오류 없이 1초 만에 즉시 단일 영상 다운로드가 시작되도록 보장할 것.
     2. **유튜브 쿠키 연동 실패 시 무쿠키 1회 자동 재시도 (Fallback) 필수**: 크롬에서 추출된 세션 쿠키(Netscape 쿠키)를 전달하여 다운로드할 때, 쿠키 만료나 구글의 자동화 요청 봇 감지로 인해 `yt-dlp`가 에러를 반환하는 경우 즉시 실패 처리하지 말고 **자동으로 쿠키를 제거한 순수 스트림으로 1회 즉시 재시도(Fallback)**하여 일반 공개 영상이 허무하게 실패하지 않도록 완벽 방어할 것.

---

# 3. easydownload 빌드 및 리소스 실수 박제 (Build & Resource Traps)

### ⚠️ Winsock2 와 Windows.h 헤더 충돌 (`error C2011: 'sockaddr': struct 형식 재정의`)
- **실제 실수**: 로컬 브리지 서버 소켓을 위해 `<winsock2.h>`와 `<ws2tcpip.h>`를 사용할 때, `main.cpp` 등에서 `<windows.h>`가 먼저 include되거나 `WIN32_LEAN_AND_MEAN`이 누락되어 구형 `<winsock.h>`(v1.1)가 선점 로드됨. 이로 인해 200여 개의 심벌 중복 및 구조체 재정의 컴파일 에러 발생.
- **방지 원칙**: `.vcxproj`의 `PreprocessorDefinitions`에 `WIN32_LEAN_AND_MEAN;`을 글로벌 선언하고, 모든 소스에서 `<winsock2.h>`를 `<windows.h>`보다 반드시 먼저 include할 것.

### ⚠️ 매니페스트 리소스 2중 임베딩 충돌 (`CVTRES : fatal error CVT1100`)
- **실제 실수**: `.rc` 파일에 `1 RT_MANIFEST "manifest.xml"`을 수동 선언한 상태에서, `.vcxproj`의 `<Manifest>` 항목 및 링커 옵션(`/manifest:embed`)이 활성화되어 있어 COFF 변환 시 `CVT1100: 리소스가 중복되었습니다. 형식:MANIFEST, 이름:1` 에러로 링크가 실패함.
- **방지 원칙**: MSBuild / MSVC 프로젝트에서 `<Manifest>` 태그 및 링커 매니페스트 병합을 사용할 경우, `.rc` 파일 내부의 수동 `RT_MANIFEST` 선언 라인은 반드시 제거하여 중복 임베딩을 원천 차단할 것.

### ⚠️ 리소스 컴파일러 `IDC_STATIC` 미정의 오류 (`RC2104`)
- **실제 실수**: 다이얼로그 라벨이나 그룹박스에 `IDC_STATIC`을 사용했으나, `resource.h`에 해당 매크로가 정의되어 있지 않아 rc.exe 컴파일 시 `RC2104: undefined keyword or key name: IDC_STATIC` 에러 발생.
- **방지 원칙**: `resource.h` 상단에 반드시 `#ifndef IDC_STATIC \n #define IDC_STATIC (-1) \n #endif` 가드를 필수로 배치할 것.

### ⚠️ 코어 모듈 상태 열거형(Enum) 심벌 불일치 (`error C2065: 'Failed': 선언되지 않은 식별자입니다`)
- **실제 실수**: UI 다이얼로그(`DownloadProgressDialog.cpp`)에서 작업 실패 상태를 처리할 때, 코어 `DownloadTask.h`에 정의된 `TaskStatus::Error` 대신 임의로 유추한 `TaskStatus::Failed`를 사용하여 컴파일 에러 발생.
- **방지 원칙**: 코어 상태 열거형이나 콜백을 신규 UI 대화상자에 연동할 때는 반드시 `DownloadTask.h` 등의 원본 정의를 사전 확인하고 프로젝트 전반의 통일된 열거형 심벌(Queued, Connecting, Downloading, Paused, Completed, Error)을 정확히 사용할 것.

### ⚠️ CreateDialogParam 비동기 오인 및 WM_INITDIALOG 핸들 바인딩 누락 (진행바 멈춤 버그)
- **실제 실수**: `CreateDialogParamW()` 호출 후 전역 상태 맵에 핸들을 등록하는 구조로 작성하였으나, `CreateDialogParamW`는 함수 반환 전에 동기식으로 `WM_INITDIALOG`를 먼저 호출함. 이로 인해 `WM_INITDIALOG` 시점에 상태 객체를 찾지 못해 컨트롤 핸들(`hProgressBar`, `hSegmentBar`)이 모두 `NULL`로 남아 타이머 갱신 메시지(`SendMessage(NULL, PBM_SETPOS, ...)`)가 무시되어 다운로드 중에도 진행바가 전혀 움직이지 않는 치명적인 버그 유발.
- **방지 원칙**: 모달리스 다이얼로그 생성 시 `WM_INITDIALOG` 내부에서 `SetWindowLongPtrW(hDlg, GWLP_USERDATA, (LONG_PTR)pState)`를 통해 상태 객체와 컨트롤 핸들을 창 생성 즉시 완전하게 바인딩하고, 리소스 선언(`.rc`) 시에도 프로그레스 바에는 `PBS_SMOOTH | WS_CHILD | WS_VISIBLE | WS_BORDER`를 필수로 명시할 것.

### ⚠️ Windows 배치 스크립트(.bat) 한글 깨짐 (CP949 vs UTF-8 인코딩)
- **배경**: 한국어 Windows 명령 프롬프트(`cmd.exe`)는 기본 콘솔 인코딩으로 CP949(코드페이지 949)를 사용함.
- **실제 실수**: `install_extension.bat` 등 한글 안내가 포함된 윈도우 배치 파일을 일반 UTF-8로 저장하여, 기본 콘솔 환경(`cmd.exe` 기본 코드페이지 949)에서 실행 시 한글 텍스트가 전부 모지바케(깨진 문자)로 출력됨.
- **방지 원칙**: 윈도우 콘솔 명령 프롬프트(`cmd.exe`)용 배치 파일(`.bat`)은 UTF-8이 아닌 한국어 Windows ANSI 규격인 **CP949(EUC-KR)**로 명시적으로 인코딩하여 저장할 것.

### ⚠️ 무분별한 트레이 알림(Balloon / Toast) 스팸 및 알림음 방지 (`NIIF_NOSOUND`)
- **실제 실수**: 창을 닫을 때(`WM_CLOSE`)나 백그라운드로 최소화할 때마다 `ShowTrayNotification()`을 호출하여 시스템 트레이 알림 풍선과 Windows 알림 경고음("딩동~")을 연속으로 재생시켜 사용자에게 소음 피로감을 유발함.
- **방지 원칙**: 
  1. 창 닫기(`WM_CLOSE`)나 시작 시 최소화는 조용히 숨김(`ShowWindow(SW_HIDE)`) 처리만 수행하고 불필요한 트레이 알림을 일절 띄우지 말 것.
  2. 트레이 알림을 발송해야 하는 필수 상황에서도 `dwInfoFlags`에 반드시 `NIIF_NOSOUND`를 기본 지정하여 Windows 시스템 사운드가 사용자의 작업을 방해하지 않도록 할 것.

### ⚠️ 확장자별/카테고리별 다운로드 지정 폴더 우회 및 기본 폴더 하드코딩 버그
- **실제 실수**: 사용자가 환경 설정에서 동영상(`Category_video`) 등 특정 확장자의 전용 저장 폴더를 지정했음에도 불구하고, 비디오 다운로드 대화상자(`VideoDownloadDialog.cpp`)나 크롬 확장 수신 루틴(`WM_EXT_DOWNLOAD`)에서 파일명에 따른 카테고리 경로(`GetTargetFolderForFilename`)를 평가하지 않고 `GetDefaultDownloadDir()`(기본 폴더)를 하드코딩 호출하여 지정된 폴더가 무시되는 심각한 결함을 유발함.
- **방지 원칙**: 
  1. 새 다운로드, 비디오 다운로드, 브라우저 확장 인터셉트 등 모든 경로 결정 시점에는 파일명/확장자를 바탕으로 항상 `Settings::Instance().GetTargetFolderForFilename(filename)`을 최우선 평가하여 지정된 카테고리 폴더로 분기할 것 (지정되지 않은 경우에만 기본 폴더로 폴백).
  2. 다운로드 입력 대화상자에는 사용자가 최종 저장 위치를 눈으로 확인하고 즉시 변경할 수 있도록 '저장 위치' 에디트와 '찾아보기' 버튼을 필수로 구비할 것.

### ⚠️ 웹 비디오 감지 오버레이 버튼 화면 가림(Occlusion) 및 부피 방지 원칙
- **실제 실수**: 웹 비디오 위에 긴 텍스트 버튼(`⚡ 이 동영상 다운로드 ▾`)을 영상 화면 내부(`top: 12px, right: 12px`)에 크게 배치하여, 영상 재생 중 자막이나 상단 컨트롤을 가리는 심각한 UX 불편을 초래함.
- **방지 원칙**: 
  1. 비디오 다운로드 버튼은 영상 화면 안쪽을 가리지 않도록 **영상 프레임 바로 위쪽 바깥(`top: -30px`)**에 배치할 것.
  2. 버튼 형태는 부피가 큰 텍스트 배너가 아닌 **초소형 컴팩트 아이콘(28×28px, 📥 SVG)**으로 구현하고, 툴팁을 제공하며 화질/용량 메뉴는 클릭 시에만 드롭다운으로 펼쳐지도록 구성할 것.

### ⚠️ 동일 파일명 다운로드 시 덮어쓰기 방지 및 자동 넘버링 원칙 (`GenerateUniqueSavePath`)
- **실제 실수**: 이미 다운로드 완료된 파일과 동일한 이름의 파일을 다시 다운로드하거나 큐에 동일 파일명 작업이 있는 상태에서 새 작업을 등록할 때, `CreateFileW(..., OPEN_ALWAYS)`로 기존 파일을 그대로 덮어쓰거나 `file (1).ext` 등의 번호 증분 처리를 하지 않아 기존 데이터를 유실시키는 치명적인 결함을 유발함.
- **방지 원칙**: 
  1. 다운로드 작업 등록 전 또는 대화상자 경로 생성 시 `PathFileExistsW` 및 활성 작업 큐 조회를 통해 동일 파일명이 존재할 경우 자동으로 `(1)`, `(2)` 접미사를 붙이는 `GenerateUniqueSavePath`를 중앙 집중형으로 호출하여 고유 저장 경로를 확정할 것.
  2. 다운로드 입력 대화상자(`NewDownloadDialog`, `VideoDownloadDialog`)에서도 파일명 변경 시 중복 검사를 실시간으로 연동하여 사용자가 직관적으로 최종 저장 파일명을 확인할 수 있도록 할 것.

### ⚠️ 클라우드 스토리지(Gofile 등) 다운로드 실패 방지: Manifest 권한, Root 도메인 쿠키, WinHTTP 리다이렉트/Referer
- **실제 실수**: Gofile.io 등 최신 클라우드 스토리지는 서브도메인 다운로드 서버(`store-eu-par-10.gofile.io`) 호출 시 루트 도메인(`.gofile.io`)의 세션 토큰 쿠키와 일치하는 `Referer`(`https://gofile.io/`)를 강제함. 확장 프로그램 `manifest.json`에 `"cookies"` 권한이 누락되어 쿠키 조회가 차단되었고, 대상 호스트 쿠키만 조회하여 루트 쿠키를 누락했으며, C++ 엔진에서도 `Referer` 헤더 누락 및 `WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS` 부재로 인해 다운로드 대신 3KB HTML 차단 페이지를 수신하는 결함을 발생시킴.
- **방지 원칙**: 
  1. 확장 프로그램 매니페스트에 `"cookies"` 권한을 포함하고, 대상 URL뿐만 아니라 부모 루트 도메인(`origin`, `.gofile.io` 등)의 쿠키까지 통합 수집(`chrome.cookies.getAll`)하여 백엔드로 전달할 것.
  2. C++ `HttpEngine`에서는 요청 시 `Referer` 헤더를 누락 없이 조합하여 전송하고, `WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS`를 설정하여 크로스 도메인 리디렉션을 안전하게 추적할 것.

### ⚠️ 동적 가속 분할 청크 큐 누락 방지 및 완료 보정 원칙 (`TryStealWork` Orphan Chunk 방지)
- **실제 실수**: `Adaptive speed-ramping`에서 다운로드 속도 가속을 위해 `TryStealWork(stealRange)`를 통해 기존 청크를 동적 분할하고 `m_chunks`에 신규 청크를 등록했으나, 분할된 `stealRange`를 작업 큐(`m_rangeQueue`)에 `push_back`하지 않고 새 워커 스레드만 띄움. 이로 인해 생성된 1~2개 청크는 어느 스레드도 할당받지 못한 고아 청크(`downloaded: 0, completed: false`)로 남아, 파일 전체는 100% 정상 다운로드되었음에도 분할 진행 화면(SegmentBar)에서는 다운로드가 끝날 때까지 1~2개 청크가 미완료(파란색/빈칸) 상태로 남는 황당한 UI 결함을 유발함.
- **방지 원칙**: 
  1. 동적 작업 분할(Work-Stealing) 시 새로 분리된 청크 범위(`stealRange`)는 반드시 작업 큐(`m_rangeQueue`)에 즉시 등록(`push_back`)하여 워커 스레드가 정상 인수하도록 보장할 것.
  2. 쪼개진 원본 청크를 다운로드 중인 기존 워커 스레드 역시 동적으로 단축된 `effectiveEndByte`를 실시간 확인하여 중복 다운로드 없이 즉시 완료 처리할 것.
  3. 작업 완료(`TaskStatus::Completed`) 시점에는 `m_chunks`의 모든 세그먼트 상태를 `cp.completed = true`, `downloadedBytes = chunkTotal`로 명시적 강제 동기화하여 분할 화면이 100% 에메랄드 그린으로 완성되도록 할 것.

### ⚠️ 외부 임베드 플레이어 비디오 탐지를 위한 Chrome 확장 iframe 주입 원칙 (`all_frames: true`)
- **실제 실수**: Pornavhd, Streamtape, Doodstream 등 대다수 웹 비디오 사이트는 플레이어를 `<iframe>`으로 임베드하여 서비스함. 확장 프로그램 `manifest.json`에 `"all_frames": true`가 누락되어 최상위 부모 창에만 `content.js`가 주입되고, 정작 실제 `<video>` 태그가 존재하는 iframe 내부에는 스크립트가 실행되지 않아 다운로드 버튼이 전혀 나타나지 않는 심각한 탐지 실패를 초래함.
- **방지 원칙**: 
  1. 비디오 스니핑이나 DOM 오버레이를 수행하는 확장 프로그램의 `content_scripts`에는 반드시 `"all_frames": true`를 명시하여 모든 iframe 내부의 미디어 태그까지 빈틈없이 탐지할 것.
  2. `play`, `playing`, `loadedmetadata`, `canplay` 등 미디어 재생 이벤트를 캡처 모드로 리스닝하여, 재생 버튼을 누르는 순간 지연 생성되는 비디오 태그도 즉각 포착하여 다운로드 아이콘을 부착할 것.
  3. 브라우저 툴바 액션 아이콘에는 전용 팝업 메뉴(`default_popup: "popup.html"`)를 항상 제공하여, 웹페이지 내 오버레이가 가려진 환경에서도 사용자가 툴바 클릭 한 번으로 감지된 스트림 목록을 확인하고 즉시 다운로드할 수 있도록 보장할 것.

### ⚠️ HLS(M3U8) 다운로드 시 코어 엔진(`DownloadTask::WorkerLoop`) 연동 누락 및 Referer 차단 방지
- **실제 실수**: `HlsDownloader::DownloadHlsStream` 세그먼트 병합 모듈이 구현되어 있었음에도, 실제 다운로드를 총괄하는 `DownloadTask::WorkerLoop`에서 HLS 여부를 분기하지 않고 `.m3u8` 텍스트 파일 자체를 단일 파일로 다운로드하려 시도함. 또한 비디오 작업 등록 시 `referer`를 누락하여 `recordplay.biz` 등 동영상 CDN 서버가 403 Forbidden으로 차단해 동영상 다운로드가 완전히 실패하고 다중 화질 목록도 뜨지 않는 치명적인 결함을 유발함.
- **방지 원칙**: 
  1. `DownloadTask::WorkerLoop` 최상단에서 `.m3u8` 또는 `m_isHls` 플래그를 검사하여 `HlsDownloader::DownloadHlsStream`으로 즉시 분기하고, 모든 `.ts` 세그먼트를 멀티스레드로 수신하여 타겟 파일로 무손실 순차 병합하도록 파이프라인을 완전하게 연결할 것.
  2. M3U8 마스터/미디어 파싱 및 세그먼트 다운로드 전 과정에 원본 페이지 URL(`referer`)을 필수로 전달하여 스트리밍 CDN의 도난 방지 차단(Hotlinking 403)을 원천 방지할 것.
  3. `index-f3-v1-a1.m3u8` 같은 서브 화질 주소가 인입된 경우, 동일 경로의 상위 마스터(`master.m3u8` 또는 `index.m3u8`)를 스마트 탐색하여 1080p, 720p, 480p 등 전체 화질 목록을 빠짐없이 선택할 수 있도록 보장할 것.
  4. 세그먼트 다운로드 루틴에는 최소 3회의 지수 백오프 재시도(Retry) 루프를 장착하여 네트워크 불안정으로 인한 세그먼트 누락 실패를 철저히 방어할 것.

### ⚠️ Iframe 내부 오버레이 렌더링 차단 및 최상위 부모 창 바깥 배치 원칙 (IDM 스타일 플레이어 상단 앵커링)
- **실제 실수**: `all_frames: true`를 적용한 상태에서 `content.js`가 iframe 내부에서 실행될 때 `<video>`의 `rect.top`이 0이 됨. 이로 인해 버튼이 플레이어 영상 화면 내부(`top: 6px`)에 강제로 렌더링되어 영상 자막과 재생 컨트롤을 가리고 시야를 방해하는 치명적인 UI 결함 발생.
- **방지 원칙**: 
  1. `window.top !== window.self`인 서브프레임(iframe) 내부에서는 DOM 버튼이나 스타일 주입을 원천 차단하고, 순수 비디오 재생 이벤트 포착 및 `chrome.runtime.sendMessage({ action: "videoDetected" })` 통지만 수행할 것.
  2. 다운로드 버튼 UI는 오직 최상위 창(`window.top`)에서만 생성하되, `<video>`뿐만 아니라 플레이어 `<iframe>`의 바운딩 렉트(`getBoundingClientRect()`)를 감지하여 해당 플레이어 프레임의 **바깥 바로 위(`top = rect.top - 34px`)**에만 정확하게 배치할 것.

### ⚠️ 인페이지 비디오 다운로드 트리거 버튼 폼 팩터 및 하드웨어 3D 금속 렌더링(Metallic Skeuomorphism) 원칙
- **실제 실수**: 인페이지 다운로드 버튼에 "동영상 다운로드"와 같은 긴 텍스트를 포함하여 바 형태로 렌더링하거나 플랫(Flat)한 원색으로 칠해 웹 플레이어 화면과 어색하게 겉돌고 시야를 가리는 답답한 레이아웃을 초래함.
- **방지 원칙**:
  1. 인페이지 다운로드 버튼은 불필요한 텍스트 라벨 없이 **30×30px 규격의 컴팩트한 정사각 📥 다운로드 아이콘 단독 버튼**으로 축소 배치하고, 상세 화질/용량 선택은 클릭 시 드롭다운 메뉴로 제공할 것.
  2. 단순 플랫 컬러 대신 **하드웨어 기계 가공 느낌의 3D 금속 질감(Skeuomorphic Metal)**을 적용할 것:
     - **다크 티타늄 (건메탈 3D)**: 깊이감 있는 흑연 스틸 그라디언트(`linear-gradient(145deg, #374151 0%, #1f2937 35%, #111827 75%, #0a0e17 100%)`) + 상단 하이라이트 림(`inset 0 1px 1px rgba(255, 255, 255, 0.4)`) + 하단 음영 림(`inset 0 -2px 3px rgba(0, 0, 0, 0.75)`).
     - **실버 크롬 (알루미늄 3D)**: 광택 알루미늄 그라디언트(`linear-gradient(145deg, #ffffff 0%, #e2e8f0 25%, #cbd5e1 55%, #94a3b8 85%, #64748b 100%)`) + 상단 반사 림(`inset 0 1.5px 1.5px #ffffff`) + 하단 금속 테두리(`inset 0 -2px 3px rgba(71, 85, 105, 0.65)`).
  3. **실시간 테마 동기화**: 브라우저 확장 팝업, 인라인 드롭다운 푸터, 데스크톱 환경설정창 어디에서든 테마를 변경하면 `chrome.storage.onChanged`를 통해 페이지 새로고침 없이 즉시 모든 탭의 비디오 버튼에 클래스가 실시간 교체 반영되도록 보장할 것.

### ⚠️ 다운로드 목록 삭제 동작의 안전성 및 단순성 원칙 (목록 삭제와 디스크 파일 분리)
- **실제 실수**: 다운로드 리스트에서 항목 삭제 시 `MB_YESNOCANCEL` 메시지박스를 띄워 파일까지 함께 지울지 번거롭게 질의하거나 혼란을 유발함.
- **방지 원칙**: 작업 관리자 목록에서의 삭제는 항상 **다운로드 큐/목록에서만 삭제(`deleteFile = false`)**하도록 동작을 일원화하고, 원본 파일의 디스크 보존을 기본 원칙으로 삼을 것.

### ⚠️ 다운로드 진행창 버튼 좌우 레이아웃 및 완료 시 닫기 UX 원칙
- **실제 실수**: 진행창의 완료 후 동작에 대한 고려 없이 '취소' 버튼만 유지되어, 다운로드 완료 후 사용자가 직관적으로 창을 닫을 수 있는 '닫기' 버튼이 부재함. 또한 버튼 배치가 우측에 편중되거나 파일 열기 버튼 위치가 부자연스러웠음.
- **방지 원칙**:
  1. 진행창 하단 버튼은 **좌측(Left)에 파일/폴더 접근(`파일 열기`, `폴더 열기`)**, **우측(Right)에 작업 제어(`일시정지`, `취소/닫기`)**로 시각적 역할을 명확히 분리할 것.
  2. 다운로드가 완료(`TaskStatus::Completed`)되면 즉시 `취소` 버튼을 **`닫기`**로 자동 전환하고 `일시정지` 버튼은 숨겨(Hide), 사용자가 엔터/Esc나 클릭 한 번으로 자연스럽게 창을 닫을 수 있도록 완결할 것.

### ⚠️ M3U8 스트리밍 분할 화면(SegmentBar) 미표시 방지 및 청크 상대 스팬(Span) 렌더링 원칙
- **실제 실수**: HLS 스트림은 초기에 `m_totalBytes`가 0이고 이후 계산되더라도 수억 바이트로 증가함. `SegmentBar::Paint`에서 `totalBytes <= 0` 검사에 걸려 안내 텍스트만 표시되거나, 8개 청크의 가상 바이트 오프셋(0~8000)과 실제 파일 바이트(수억 바이트)의 스케일 불일치로 청크가 0픽셀로 찌그러져 동영상 다운로드 중 분할 화면이 전혀 나오지 않는 치명적인 렌더링 버그 발생.
- **방지 원칙**: `SegmentBar`는 `totalBytes`의 유무나 크기에 종속되지 않고, 등록된 `chunks`의 개수 및 각 청크의 상대적 비율(`chunkTotal / totalSpan`)을 기반으로 부모 영역(`innerW`)에 100% 균등 매핑하여 렌더링할 것. 이를 통해 HTTP Range 다운로드든 HLS 8분할 스트림이든 상관없이 1~8번 청크와 실시간 다운로드 진행 바가 선명하게 표시되도록 보장할 것.

### ⚠️ 크롬 확장 동영상 다운로드 2중 팝업 방지 및 원스톱 자동 시작 원칙
- **실제 실수**: 사용자가 크롬 확장 프로그램이나 웹 인페이지 메뉴에서 이미 화질(1080p 등)을 선택하고 [다운로드]를 눌렀음에도, 데스크톱 프로그램의 `WM_EXT_VIDEO` 핸들러가 또다시 `VideoDownloadDialog` 분석 창을 띄워 사용자가 또 "비디오 다운로드" 버튼을 수동으로 눌러야만 다운로드가 시작되는 불필요한 번복과 지연을 유발함.
- **방지 원칙**: 브라우저 확장으로부터 비디오 다운로드 요청(`WM_EXT_VIDEO`)이 인입되면 추가 질의나 모달 창 없이 즉시 카테고리 저장 경로를 확정하고 `AddTask(..., startImmediately = true)`로 자동 시작한 뒤 진행 창(`DownloadProgressDialog`)을 전면에 표시하여 사용자가 아무런 추가 조작 없이 즉각 다운로드를 체감할 수 있도록 원스톱 자동화할 것.

### ⚠️ 다운로드 완료 후 자동 창 닫기 UX 및 사용자 선택 유지 원칙
- **실제 실수**: 완료 시 파일을 무조건 강제로 열도록 유도하여 대량 다운로드 환경에서 불필요한 프로그램 실행 폭주를 유발함.
- **방지 원칙**: "다운로드 완료 시 창 자동으로 닫기" 옵션을 기본 제공하여, 완료 시 깔끔하게 다이얼로그만 자동 종료되도록 지원하고 체크 상태를 전역 유지할 것.

### ⚠️ 완료된 작업 확인 시 진행 창 재활용 금지 및 전용 상세 정보창(Properties Dialog) 분리 원칙
- **실제 실수**: 이미 완료된 다운로드 항목을 리스트에서 열었을 때도 진행 중 창(`DownloadProgressDialog`)을 그대로 재활용함. 이로 인해 '완료 시 창 닫기' 체크박스가 켜져 있으면 창이 열리자마자 0.1초 만에 플래시처럼 닫혀버려 정보를 전혀 확인할 수 없는 치명적인 UX 결함 발생.
- **방지 원칙**:
  1. 완료된 작업(`TaskStatus::Completed`)은 진행 바나 자동 닫기 타이머가 전혀 없는 **전용 `DownloadInfoDialog`(상세 정보창)**로 분기하여 띄울 것. 사용자가 직접 [닫기]를 누르기 전까지 파일명, 용량, 전체 경로, 원본 URL, 시작/완료 시간을 안정적으로 확인하고 [파일 열기], [폴더 열기], [주소 복사]를 자유롭게 수행할 수 있도록 보장할 것.
  2. 진행 창(`DownloadProgressDialog`)에서도 실시간 다운로드 중 ➡️ 완료로 전이되는 순간에만 자동 닫기가 동작하도록 `wasActiveOnOpen` 안전 불리언 가드를 필수로 장착할 것.

### ⚠️ 다운로드 목록 우클릭 시 단일 창 강제 오픈 금지 및 표준 컨텍스트 메뉴 제공 원칙
- **실제 실수**: 리스트 항목 우클릭 시 단일 정보 창만 강제로 열려, 파일 열기, 폴더 탐색, 다운로드 주소 복사 등 자주 쓰이는 핵심 파일 액션을 수행하기 위해 다른 곳을 찾아 헤매게 만듦.
- **방지 원칙**: 우클릭(`NM_RCLICK`) 시 표준 팝업 메뉴(`TrackPopupMenu`)를 열어 **열기, 폴더 열기, 다운로드 주소 복사, 다운로드 정보/진행 창**을 즉시 선별 실행할 수 있도록 완결할 것.

### 🛡️ DPI 우회 엔진(WinDivert) 내부 이식 및 단일 바이너리 통합 원칙
- **배경**: 외부 실행 파일(`goodbyedpi.exe`)을 하위 프로세스로 실행하면 파일이 분리되어 배포가 번잡해지고 프로세스 생명주기 관리 및 재설치 파일 잠금 오류가 발생하기 쉬움.
- **방지 원칙**:
  1. **네이티브 인프로세스 스레드 통합 (외부 exe 완전 제거)**:
     - GoodbyeDPI의 핵심 패킷 프래그멘테이션 로직(TLS ClientHello 2바이트 분할, Host 헤더 변조, 위조 RST 패킷 드롭)을 `DpiBypassManager` 내부 C++ 작업 스레드로 100% 직접 구현하여 외부 `goodbyedpi.exe` 실행 파일을 완전히 제거하고 단일 프로그램(`easydownload.exe`)으로 통합할 것.
  2. **WinDivert 동적 로딩 및 안전한 생명주기**:
     - `WinDivert.dll`을 `LoadLibraryW` / `GetProcAddress`로 동적 바인딩하여 정적 라이브러리(.lib) 의존성을 없애고, 종료 시 `WinDivertClose()` 호출을 통해 즉각적인 수신 루프 탈출 및 드라이버 해제를 보장할 것.
  3. **관리자 권한 매니페스트 일원화**:
     - WinDivert 커널 드라이버 통신을 위해 `easydownload.exe`의 매니페스트 및 프로젝트 설정(`<UACExecutionLevel>RequireAdministrator</UACExecutionLevel>`)을 관리자 권한으로 통일하여 런타임 권한 충돌 및 2차 UAC 팝업을 원천 차단할 것.

### ⚠️ 재설치 시 커널 드라이버(`WinDivert64.sys`) 파일 잠금(오류 코드 32) 및 설치 중단 방지 원칙
- **실제 실수**: 기존 버전을 사용하던 사용자가 새 버전의 `EasyDownload_Setup.exe`를 설치할 때, 윈도우 커널이 이전 실행 세션의 `WinDivert1.4` 드라이버 서비스 핸들을 유지하고 있어 압축 해제 시 `CreateFileW(..., CREATE_ALWAYS)`가 `ERROR_SHARING_VIOLATION` (오류 코드 32)을 반환하며 설치가 실패함.
- **방지 원칙**:
  1. **인스톨러 압축 해제 전 드라이버 서비스 무조건 사전 정지(`stopDriverServices`)**: 실행 중인 프로세스 유무와 상관없이 설치 스레드 시작 직전에 `WinDivert1.4`, `WinDivert` 드라이버 서비스를 `OpenService` -> `ControlService(SERVICE_CONTROL_STOP)` -> `DeleteService`로 정리하고 `SERVICE_STOPPED` 전이까지 대기할 것.
  2. **동일 커널 드라이버 잠금 시 안전 재사용(Skip on Sharing Violation)**: `.sys` 드라이버나 `.dll` 파일 생성 시 오류 코드 32(공유 위반) 또는 5(액세스 거부)가 발생하더라도, 대상 위치에 이미 해당 파일이 온전히 존재한다면 전체 설치를 중단하지 않고 기존 드라이버 바이너리를 유지한 채 나머지 파일 설치를 정상 완결할 것.

### 🎬 HLS(M3U8) 비디오 다운로드 확장자 강제 교정(`.mp4`) 및 제네릭 스트림명(`index-f3-v1-a1`) 방지 원칙
- **실제 실수**: supjav.com 등 임베드 iframe 플레이어(`https://evsishere.xyz/.../index-f3-v1-a1.m3u8`)에서 영상을 다운로드했을 때:
  1. 브라우저 확장 및 데스크톱 엔진에서 파일명 확장자를 `.m3u8` 그대로 유지하여 최종 저장 파일이 `index-f3-v1-a1 (1).m3u8`이라는 재생 불가능한 플레이리스트 이름으로 저장됨 (실제 내용은 결합된 완전한 비디오임에도 확장자 오류로 일반 플레이어에서 바로 열리지 않음).
  2. iframe 내부의 `content.js`가 iframe 자체의 빈 제목이나 `웹 비디오`를 전송하고, `background.js`가 상위 탭의 제목(`tab.title`)을 상속해주지 않아 사이트 제목 대신 CDN의 내부 세그먼트 식별자(`index-f3-v1-a1`)가 파일명으로 박힘.
- **방지 원칙**:
  1. **M3U8 확장자 절대 보존 금지(`.mp4` 강제)**: HLS 스트림(`m_isHls`)은 청크 병합 시 단일 비디오 파일이 생성되므로, 브라우저 확장(`background.js`, `content.js`, `popup.js`) 및 C++ 엔진(`DownloadTask`, `HlsDownloader`, `MainWindow`, `DownloadManager`, `NewDownloadDialog`) 모든 경로에서 `.m3u8` 확장자를 즉시 제거하고 무조건 `.mp4`로 치환/강제할 것.
  2. **Iframe 미디어의 최상위 부모 탭 제목(`tab.title`) 자동 상속**: 서브프레임(iframe)은 자체 제목이 없거나 무의미하므로, 확장 프로그램 `background.js`에서 `videoDetected` 및 `downloadVideo` 수신 시 `sender.tab.id`를 통해 최상위 탭 제목(`cleanPageTitle(tab.title)`)을 우선 상속할 것.

### ⚠️ 비디오 제목 길이 제한(50자) 및 불필요한 URL 슬러그 덮어쓰기 원천 금지
- **실제 실수**:
  1. 확장 프로그램 다운로드 목록 UI에 정상 비디오 제목이 표시되어 있음에도 불구하고, 이전 패치에서 추가된 `ExtractTitleFromRefererUrl` 및 `extractSlugFromUrl`이 개입하여 사이트 도메인과 페이지 식별자를 조합한 임의의 슬러그(`supjav_469646`)로 제목을 덮어써버림.
  2. 비디오 제목 정돈 시 최대 길이 제한이 없어 불필요한 장문의 문구나 태그가 파일명 전체에 들어가 가독성을 떨어뜨림.
- **방지 원칙**:
  1. **UI 카드 타이틀 100% 보존**: 사용자가 다운로드 목록 UI 카드에서 확인하고 클릭한 제목(`titleDiv.textContent`)을 신성시하여, 데스크톱 코어(`WM_EXT_VIDEO`)나 백그라운드 스크립트에서 임의의 URL 슬러그(`supjav_469646`)로 절대 덮어쓰지 말 것. (URL 슬러그 추출은 제목이 완전히 비어있는 극단적인 경우에만 최후의 수단으로 사용할 것)
  2. **순수 기본 제목 최대 50자 제한 및 컴팩트 정리**:
     - 웹사이트 브랜딩 후미 접미사(` - SupJav`, ` | YouTube` 등)만 깔끔하게 제거하고, 화질 태그(`[1080p]`)를 분리한 순수 기본 제목의 길이를 최대 50자로 제한(`substring(0, 50).trim()`)할 것.
     - C++ `HttpEngine::SanitizeFilename(title, 50)` 및 JS `cleanPageTitle(title, 50)` 양쪽 모두에서 50자 절단을 보장하고, 최종 `[기본제목(최대50자)] + [화질태그] + [.mp4]` 규격으로 정갈하게 저장할 것.


### ⚠️ 다운로드 도중 동적 청크 재분할(`TryStealWork`) 및 스레드 무한 증설 금지 원칙 (프리징 및 중복 쓰기 방어)
- **실제 실수**: 
  1. 속도 향상을 위해 다운로드 진행 도중 2.5초마다 살아있는 청크의 `endByte`를 절반으로 쪼개고 새 청크를 등록하는 동적 Work-Stealing(`TryStealWork`) 및 워커 스레드 추가 증설 로직을 적용함.
  2. 이미 HTTP Range 요청으로 데이터를 수신 중인 기존 워커 스레드가 있는데 동일한 후반부 바이트 범위를 새 스레드가 중복 요청하여 동일 파일 오프셋에 동시 기록(`WriteFile`)하면서 파일 데이터 파손 및 서버 소켓 충돌/차단이 발생함.
  3. 에러 발생 시 죽은 스레드를 `join()`하지 않은 채 `m_workerThreads.emplace_back()`으로 새 스레드를 무한 증설하다가, UI 스레드에서 정지/취소/종료 시 `join()` 대기에 걸려 프로그램 전체가 완전히 뻗어버리는(Freezing) 치명적인 버그 유발.
  4. 또한 진행 대화상자 레이블이 사용자가 요구한 "동시 다운로드 개수" 대신 쪼개진 청크 개수인 `연결 분할: 10개`를 그대로 표시함.
- **방지 원칙**:
  1. **실행 중 동적 청크 분할(`TryStealWork`) 배제 및 고정 멀티스레드 분할 유지**: 다운로드 시작 시 대상 파일 크기에 맞춰 8개(설정값)의 정규 청크를 1회 분할한 뒤, 각 스레드가 전담하여 순차 소진하도록 아키텍처를 안정화할 것.
  2. **스레드 안전한 디스크 기록 (`m_fileWriteMutex`) 및 WinHTTP 소켓 타임아웃**:
     - 여러 워커 스레드가 단일 파일 핸들에 동시 `WriteFile`을 수행할 때 오프셋 충돌을 방지하기 위해 `std::mutex m_fileWriteMutex` 동기화 가드를 필수로 적용할 것.
     - `WinHttpSetTimeouts(hSession, 5000, 10000, 10000, 15000)`를 선언하여 서버 접속 지연 시 스레드가 영구 대기(Hang)하지 않고 15초 내에 안전하게 탈출하도록 보장할 것.
  3. **UI 표시 일원화 (`동시 다운로드: N개`)**:
     - 진행 대화상자에는 이미지(SegmentBar)로 이미 보이는 분할 개수 대신, 실제로 현재 작동 중인 워커 스레드 수(`m_activeWorkers`)를 반영하여 `동시 다운로드: N개` (연결 중, 일시정지, 완료 등)로 깔끔하게 표시할 것.


### ⚠️ 일반 다운로드 시 Referer 타이틀 추론(`ExtractTitleFromRefererUrl`) 오적용 및 단일 스트림 다운로드 즉시 종료 방지 원칙
- **실제 실수**:
  1. Chrome 확장 프로그램에서 일반 파일(ZIP, EXE, PDF 등)을 다운로드할 때 `onCreated` 시점에 파일명이 비어있는 채 전달되어 `MainWindow.cpp`의 fallback 로직인 `ExtractTitleFromRefererUrl`이 작동함. 이로 인해 사이트 도메인 뒤에 `_video`가 붙어 모든 일반 다운로드 파일명이 `sitename_video`로 둔갑하는 황당한 버그 유발.
  2. 로컬 브리지 서버(`LocalServer.cpp`)가 대용량 쿠키/헤더를 포함한 POST 요청을 단일 `recv()`로 읽어 JSON 바디가 잘려 URL이 누락되거나, 서버가 Range를 지원하지 않거나 파일 크기를 미리 알 수 없는 경우(`cp.endByte = -1`) 워커 스레드의 루프 조건(`currentOffset <= taskRange.endByte` -> `0 <= -1`이 거짓)으로 인해 단 1바이트도 받지 못하고 즉시 0바이트 완료 처리되는 치명적인 결함 발생.
- **방지 원칙**:
  1. **일반 파일 다운로드 시 비디오 타이틀 추론 배제**: `ExtractTitleFromRefererUrl`은 M3U8 또는 비디오 스트림(`isHls == true`)에만 엄격히 제한하고, 일반 파일 다운로드는 크롬이 확정한 파일명(`onDeterminingFilename`) 또는 URL 파일명, 서버 `Content-Disposition` 헤더를 최우선 적용할 것.
  2. **로컬 서버 `Content-Length` 기반 다중 TCP 패킷 완전 수신**: 로컬 브리지 서버는 `recv()` 1회 호출에 의존하지 말고, HTTP 헤더의 `Content-Length`를 파싱하여 전체 페이로드가 도착할 때까지 안전하게 누적 수신할 것.
  3. **단일 스트림/크기 미확정(`endByte < 0`) 다운로드 루프 무결성**: 서버가 Range를 지원하지 않거나 전송 인코딩(Chunked Transfer)으로 크기가 미정인 경우, `while (taskRange.endByte < 0 || currentOffset <= taskRange.endByte)`로 EOF까지 온전히 수신하고, 완료 후 `m_totalBytes = m_downloadedBytes`를 정상 동기화할 것.

### ⚠️ HLS 비디오 다운로드 8분할 구간 병렬화 및 실시간 동시 진행 렌더링 원칙
- **실제 실수**:
  - HLS 스트림 다운로드 시 워커 스레드 8개가 동시 다운로드를 수행하고 있었음에도, `DownloadTask.cpp`의 진행률 계산에서 `completedSegs / totalSegs` 전체 비율을 8개 블록에 곱해 순차적으로 인덱스를 매김 (`activeChunk = (int)(ratio * 8.0)`).
  - 이로 인해 8개 스레드가 병렬로 세그먼트를 받고 있는데도 SegmentBar 화면에서는 1번 블록이 100% 차오르고 난 뒤에야 2번 블록이 차오르는 기괴한 1개 블록 순차 진행 현상이 발생하여 사용자에게 심각한 혼란을 줌.
- **방지 원칙**:
  1. **재생목록 8분할 균등 슬라이스 배분**: `totalSegments`를 8개 워커 수에 맞춰 각 구간 `[w * N / 8, (w + 1) * N / 8)`으로 균등 분할하고, 각 워커가 자신의 전담 슬라이스를 우선 다운로드하도록 할 것.
  2. **동적 잔여 작업 스틸링(Work-Stealing)**: 자신의 슬라이스를 먼저 완수한 여유 워커는 아직 작업이 많이 남은 다른 슬라이스의 세그먼트를 실시간으로 인수하여 전체 다운로드 완료 시간을 극대화할 것.
  3. **청크별 실시간 병렬 콜백 렌더링**: 각 세그먼트 완료 시 해당 슬라이스 인덱스(`targetChunk`)의 진행률(`chunkDone / chunkTotal`)을 개별 업데이트하여, SegmentBar의 8개 블록이 화면상에서 동시에 함께 차오르는 완벽한 병렬 시각 피드백을 제공할 것.


### ⚠️ Chrome 확장 다운로드 인터셉트 시 onDeterminingFilename의 suggest() 누락 (60초 프리징) 및 디스크 사전 할당 FSCTL_SET_SPARSE 미지정 (30~60초 I/O 지연) 방지 원칙
- **실제 실수**:
  1. Chrome 확장 프로그램에서 `chrome.downloads.onDeterminingFilename` 리스너를 등록한 뒤 전달받은 `suggest()` 콜백 함수를 호출하지 않음. Chrome 브라우저 공식 규격상 `suggest()`가 호출되지 않으면 브라우저 다운로드 파이프라인 전체가 정확히 60초간 멈춰(Stall) 있다가 타임아웃 이후에야 풀림.
  2. 데스크톱 엔진(`DownloadTask.cpp`)에서 `SetFilePointerEx` + `SetEndOfFile`로 대용량 파일(수백 MB ~ 수 GB)의 크기를 사전 할당할 때, 대상 파일을 희소 파일(`FSCTL_SET_SPARSE`)로 지정하지 않아 Windows NTFS 드라이버가 전체 디스크 클러스터를 동기식으로 0(Zero)으로 채우는(Zero-Fill) 무거운 디스크 쓰기 I/O를 수행함 (30초 ~ 60초 이상 소요).
  3. 이 두 가지가 결합되어 사용자가 일반 파일 다운로드를 클릭했을 때 실제로 다운로드가 시작되기까지 총 1~2분의 극심한 대기 시간이 발생하는 치명적인 사용자 경험 저하를 유발함.
- **방지 원칙**:
  1. **onDeterminingFilename 리스너 내 suggest() 즉시 동기 호출**: `chrome.downloads.onDeterminingFilename.addListener((item, suggest) => { ... })` 진입 즉시 1행에서 `suggest({ filename: item.filename, conflictAction: "uniquify" })`를 동기식(0ms)으로 호출하여 Chrome의 60초 파이프라인 대기를 즉시 해제할 것.
  2. **디스크 사전 할당 시 DeviceIoControl(FSCTL_SET_SPARSE) 필수 선행**: 멀티파트 분할 다운로드를 위해 `SetEndOfFile`을 호출하기 직전에 반드시 `DeviceIoControl(hTargetFile, FSCTL_SET_SPARSE, ...)`를 호출하여 희소 파일로 지정할 것. 이를 통해 수 기가바이트 파일이라도 디스크를 0으로 채우는 낭비 없이 0.001초(즉각) 만에 파일 크기 할당을 완료해야 함.


### ⚠️ WinHttp Referer 중복 헤더 전송 금지 및 CDN 안티 핫링크(403 Forbidden) 대응 원칙
- **실제 실수**:
  1. `WinHttpOpenRequest`의 5번째 인자(`pwszReferrer`)에 `referer`를 전달하면서, 동시에 `WinHttpSendRequest`의 추가 헤더(`headers`)에도 `Referer: ...\r\n`을 함께 덧붙임.
  2. 이로 인해 WinHttp가 네트워크 패킷에 `Referer` 헤더를 2회 중복 전송함. Cloudflare WAF를 사용하는 비디오 스트리밍 CDN(`surrit.com` 등)은 중복 헤더를 비정상/공격 트래픽으로 간주하여 즉시 `403 Forbidden`을 반환하며 재생목록 및 세그먼트 수신을 전면 차단함.
  3. 또한 사용자가 CDN URL(`https://surrit.com/.../playlist.m3u8`)만 복사해 '새 다운로드'에 직접 입력하는 경우, `referer`가 비어있어 CDN의 도메인 검증을 통과하지 못하고 403 차단이 발생함.
- **방지 원칙**:
  1. **WinHttpOpenRequest pwszReferrer 중복 제거**: `WinHttpOpenRequest`의 5번째 인자는 무조건 `WINHTTP_NO_REFERER`로 지정하고, Referer는 `headers` 문자열(`Referer: ...\r\n`)을 통해서만 단 1회 정확하게 주입할 것.
  2. **HTTP/2 프로토콜 플래그 활성화**: Cloudflare/CDN WAF의 핑거프린팅 차단을 방지하기 위해 `WINHTTP_PROTOCOL_FLAG_HTTP2`를 기본 활성화할 것.
  3. **전용 비디오 CDN의 Origin Referer 자동 보정(Fallback)**: 사용자가 Referer 없이 전용 CDN URL(예: `surrit.com` 등)을 직접 입력한 경우에도, 엔진 레벨에서 원본 사이트 도메인(`https://missav123.com/`)을 `effectiveReferer`로 자동 보정하여 단 한 번의 실패도 없이 100% 정상 수신되도록 보장할 것.

### 🌐 '관리 브라우저(조직에서 관리함)' 환경에서의 보안 DNS (DoH) 우회 및 원클릭 제어 원칙
- **배경**: 인강 플레이어(EBS, 자격증 사이트 등)나 특정 보안 프로그램/확장 프로그램이 설치된 PC는 윈도우 레지스트리 정책(`SOFTWARE\Policies\Google\Chrome`)이 등록되어 Chrome이 스스로를 '조직에서 관리하는 브라우저'로 인식하고 브라우저 설정 내 [보안 DNS 사용] 옵션을 비활성화(회색 잠금) 처리함.
- **원인**: DPI 우회(포트 443 SNI 분할)가 켜져 있어도 도메인 질의(포트 53 DNS)가 통신사 검열 DNS로 전달되면 가짜 IP/타임아웃으로 인해 차단 사이트 접속 시 여러 번 새로고침을 반복해야만 열리는 치명적인 불편 유발.
- **방지 원칙**:
  1. **정책 레지스트리를 통한 DoH 강제 주입**: Chrome이 '관리 브라우저' 상태일 때 브라우저 UI로는 DoH를 켤 수 없으므로, 역으로 관리 정책 레지스트리(`HKCU` 및 `HKLM`의 `SOFTWARE\Policies\Google\Chrome`)에 `DnsOverHttpsMode="secure"`, `DnsOverHttpsTemplates="https://chrome.cloudflare-dns.com/dns-query"`를 등록하여 Chrome이 통신사 DNS를 거치지 않고 Cloudflare 1.1.1.1로 암호화 질의하도록 완벽 강제화할 것.
  2. **원클릭 복원 보장**: 사용자가 설정을 되돌리고 싶을 때 언제든지 동일 레지스트리 값을 원클릭으로 안전하게 삭제(`RegDeleteValueW`)하여 기본값 복원이 가능하도록 환경 설정 다이얼로그 및 메뉴에 상태 표시와 토글 액션을 제공할 것.

### 🛡️ DPI 패킷 분할(SNI Fragmentation)의 연속 전송 재조립 방어: 역순 전송(Out-of-Order Delivery) 및 1ms 미세 지연 원칙
- **실제 현상**:
  - `mrjav.net` 등 해외 단독 호스팅(고정 IP) 차단 사이트의 경우, 일반적인 TLS ClientHello 분할(step 0 ➡️ step 1)을 0ms 간격으로 연속 송출하면 국내 통신사 최신 DPI 검열 장비가 네트워크 패킷 큐에서 두 조각을 다시 결합(TCP Reassembly)하여 도메인을 읽어내고 즉시 위조 RST 패킷을 날려 연결을 차단(`Connection reset`)함.
  - 이로 인해 사용자가 5~10번 새로고침을 누르다가 우연히 회선 지연(Jitter)으로 패킷 간 간격이 벌어졌을 때만 어쩌다 접속되는 치명적인 연결 불안정이 발생함.
- **방지 원칙**:
  1. **역순 송출 (Out-of-Order Delivery)**: 2번째 뒷부분 조각(`SeqNum = Original + 2`)을 네트워크에 먼저 전송하고, 1번째 앞부분 조각(`SeqNum = Original`)을 뒤이어 송출할 것. 통신사 검열 장비는 역순으로 들어온 TCP 세그먼트를 재조립하지 못해 포기하지만, 목적지 웹서버(Linux/Nginx 등)는 표준 TCP Out-of-Order 버퍼를 통해 100% 정상 조립하여 첫 시도에 즉시 응답함.
  2. **1ms 미세 지연 (Micro-Sleep)**: 2번 조각과 1번 조각 사이에 `std::this_thread::sleep_for(1ms)` 지연을 두어 통신사 라우터의 버퍼 병합을 원천 무력화할 것.

### 🛡️ TLS 레코드 헤더 2바이트 분할의 치명적 맹점 방어: RFC 기반 SNI Host Split(도메인 중간 절단) 원칙
- **실제 실수/맹점**:
  - 기존 방식은 패킷 맨 앞의 TLS 레코드 헤더 2바이트(`0x16 0x03`)만 쪼개어 보냄 (`fragSize = 2`).
  - 그러나 실제 대상 도메인(`mrjav.net`)은 ClientHello 패킷 내부의 150~200바이트 부근(SNI 확장)에 위치함.
  - 이로 인해 2번 뒷조각 안에 도메인 이름 전체(`mrjav.net`)가 100% 온전하게 잔존하여, 통신사 검열 장비가 2번 조각을 열어보고 도메인을 온전히 읽어내어 즉시 가짜 RST 차단을 실행함. 사용자가 수십 번 클릭해야 우연히 뚫리는 치명적인 불완전 우회를 유발함.
- **방지 원칙**:
  1. **정밀 SNI 오프셋 파서 내장 (`FindSniOffset`)**:
     - ClientHello의 Session ID, Cipher Suites, Compression Methods를 정확히 건너뛰고 Extension Type `0x0000` (SNI) 내부의 실제 도메인 문자열 시작 바이트 오프셋을 바이트 단위로 정확히 추출할 것.
  2. **도메인 문자열 한가운데 절단 (`fragSize = sniOffset + 2`)**:
     - 레코드 헤더가 아닌 도메인의 2번째 글자 위치(예: `"mr"` 과 `"jav.net"` 사이)를 기준으로 패킷을 양분할 것.
     - 1번 조각: 도메인 앞 2글자만 포함 (`mr`)
     - 2번 조각: 도메인 나머지 글자부터 포함 (`jav.net`)
     - 양쪽 어느 조각에도 전체 도메인 완성형 문자열(`mrjav.net`)이 일절 존재하지 않으므로, 통신사 DPI 장비의 키워드 매칭 필터가 100% 원천 무력화됨.
  3. **조각 간 1ms 지연 및 순차 송출**:
     - 분할 조각 사이에 1ms 지연을 주어 라우터 레벨의 TCP 결합을 막고, 서버에는 정상 순서로 도달시켜 단 1밀리초의 타임아웃도 없이 즉각적인 첫 시도 `200 OK` 응답을 완벽 보장할 것.

### 🛡️ Chrome의 HTTP/3 QUIC (UDP 443) 우선 시도로 인한 첫 클릭 딜레이 방어: 아웃바운드 UDP 443 자동 차단(Drop) 원칙 (GoodbyeDPI -q 규격)
- **실제 현상**:
  - Chrome 브라우저는 최신 사이트에 접속할 때 기본적으로 HTTP/3 (QUIC / UDP 443) 프로토콜을 항상 먼저 시도함.
  - DPI 우회 엔진이 TCP 443 패킷만 가공하고 UDP 443을 방치할 경우, 암호화되지 않은 QUIC ClientHello 패킷이 통신사에 노출되어 첫 번째 시도가 먹통/타임아웃(수 초 지연)을 겪음.
  - 이로 인해 사용자가 1~2번 더 클릭하거나 새로고침을 해야 Chrome이 비로소 "UDP 접속 불가"를 인지하고 TCP 443으로 전환하여 뒤늦게 열리는 사용자 경험 저하를 유발함.
- **방지 원칙**:
  1. **WinDivert 필터에 UDP 443 포함**: `((outbound && !loopback && (tcp.DstPort == 80 || tcp.DstPort == 443 || udp.DstPort == 443)) || (inbound && !loopback && tcp.Rst))`
  2. **아웃바운드 UDP 443 즉시 폐기 (Drop)**:
     - `addr.Direction == WINDIVERT_DIRECTION_OUTBOUND && pUdpHdr && ntohs(pUdpHdr->DstPort) == 443` 조건 감지 시 패킷을 네트워크로 보내지 않고 즉시 드롭(`continue`).
     - 이를 통해 Chrome이 UDP 대기 타임아웃 없이 0밀리초(즉각) 만에 TCP 443(HTTPS)으로 전환하도록 강제하여, 첫 번째 클릭 한 번에 1초 만에 사이트가 즉시 로딩되도록 보장할 것.

### 🛡️ SNI 도메인 분할과 역순 전송(Reverse Sending)의 상호 결합 필수 원칙
- **실제 현상 및 실수**:
  - 도메인 중간을 잘랐더라도 순서대로(0 ➡️ 1ms 지연 ➡️ 1) 보내면, 통신사 감시 라우터가 1번 앞조각을 버퍼링했다가 뒤이어 오는 2번 뒷조각과 결합하여 도메인을 복원해버림.
  - 이로 인해 20번 이상 클릭해야 통신사 버퍼 타이머가 우연히 어긋나며 겨우 열리는 불완전 우회 현상 발생.
- **방지 원칙**:
  - **도메인 중간 절단(Host Split)과 역순 송출(2번 뒷조각 먼저 ➡️ 1ms 지연 ➡️ 1번 앞조각)을 반드시 결합할 것.**
  - 통신사는 2번 뒷조각을 먼저 받아 순서가 맞지 않아 조립을 완전히 포기하고, 1번 조각은 도메인의 앞 2글자만 들어있어 매칭되지 않음.
  - 목적지 웹서버는 Out-of-Order 큐를 통해 즉각 정상 조립하여 단 한 번의 클릭에 즉시 응답을 보장함.

### 🎬 HLS fMP4 / CMAF 규격의 `#EXT-X-MAP` 초기화 세그먼트(`ftyp`/`moov`) 누락으로 인한 재생 불가 방지 원칙
- **실제 현상 및 실수**:
  - `xhzone.life` 등 최신 HLS 스트리밍 사이트에서 다운로드한 비디오 파일이 팟플레이어, VLC, 윈도우 미디어 플레이어 등 어떤 플레이어에서도 재생되지 않고 `Invalid MP4 header / 손상된 포맷` 오류를 냄.
  - 최신 HLS v6 규격(fMP4/CMAF)은 `.ts`(MPEG-TS)가 아닌 `.m4s` 프래그먼트를 사용함.
  - 영상 해상도, AV1/HEVC/AAC 코덱 헤더, 트랙 정보(`ftyp`, `moov` 박스)는 M3U8 상단의 `#EXT-X-MAP:URI="init.mp4"`로 지정된 미디어 초기화 세그먼트에만 존재하며, 각 `.m4s` 세그먼트는 순수 프래그먼트 데이터(`moof`, `mdat`)만 담고 있음.
  - 기존 `HlsDownloader`가 `#EXT-X-MAP` 태그를 파싱하지 않고 오직 `.m4s` 조각들만 이어붙여, 생성된 `.mp4` 파일에 필수 파일 헤더가 누락되어 `moof`로 시작하는 비정상 파일이 생성됨.
- **방지 원칙**:
  1. **`#EXT-X-MAP:URI="..."` 필수 파싱**: M3U8 파서(`ParsePlaylist`)에서 `#EXT-X-MAP:` 라인을 감지하여 초기화 세그먼트의 상대 경로를 절대 URL(`ResolveUrl`)로 변환하고 `initSegmentUrl`에 반드시 저장할 것.
  2. **초기화 세그먼트 선행 수신 및 파일 최상단(오프셋 0번) 선두 결합**:
     - 워커 스레드가 `.m4s` 세그먼트를 받기 전, `initSegmentUrl`을 우선 다운로드(최대 3회 재시도).
     - 최종 파일 병합 단계에서 대상 타겟 파일의 0번 오프셋에 `init_segment.mp4`의 바이너리(`ftyp` + `moov`)를 먼저 기록한 뒤, 그 뒤로 `.m4s` 세그먼트들을 순차 이어붙일 것.
     - 이를 통해 다운로드 완료 즉시 모든 미디어 플레이어 및 브라우저에서 100% 오류 없이 매끄럽게 재생되는 완전한 ISO BMFF 표준 MP4 파일을 보장할 것.

### 🎬 YouTube / DASH 암호화 스트림(`googlevideo.com`) 다운로드 및 `yt-dlp` 자동 파이프라인 연동 원칙
- **실제 현상 및 원인**:
  - 유튜브(YouTube)는 M3U8이나 단순 직링크를 일절 제공하지 않고, 구글 전용 DASH 스트림을 사용함.
  - 비디오와 오디오 트랙이 완전히 분리되어 별도 전송되며, 자바스크립트 서명(Signature Cipher / `n` challenge)으로 보호되어 있어 일반 HTTP 요청 시 `watch.html` 웹페이지 코드만 다운로드되거나 403 차단이 발생함.
  - 구글 크롬 정책상 확장 프로그램의 유튜브 직접 스니핑이 차단되어 일반 M3U8 감지기로는 목록에 잡히지 않음.
- **방지 및 구현 원칙**:
  1. **`yt-dlp` 독립 바이너리 정식 내장 탑재**:
     - `tools/yt-dlp.exe`를 공식 포함하고, `.vcxproj`의 `PostBuildEvent` 및 EasyInstall 패키징 파이프라인에 포함시켜 배포 산출물에 기본 내장할 것.
  2. **유튜브 URL 감지 시 전용 스마트 파이프라인 자동 직결 (`DownloadTask`)**:
     - `youtube.com/watch`, `youtu.be/`, `youtube.com/shorts/` URL 수신 시, 일반 `QueryUrlInfo` 대신 `HlsDownloader::DownloadWithYtDlp`로 즉시 라우팅할 것.
     - 다운로드 전 `HlsDownloader::GetVideoTitleWithYtDlp(url)`로 실제 영상 제목을 획득하여 파일명을 자동 설정할 것.
     - `-f "bv*[ext=mp4]+ba[ext=m4a]/b[ext=mp4]/best" --merge-output-format mp4` 옵션을 강제하여 최고화질(1080p 60fps, 4K 등) 영상과 고음질 음향이 결합된 단일 `.mp4` 파일로 무손실 병합할 것.
  3. **브라우저 확장 프로그램 유튜브 탭 자동 연동 (`popup.js`, `content.js`)**:
     - 사용자가 유튜브 시청 중 확장 팝업을 열거나 페이지 내에서 `YouTube 최고 화질 (1080p/4K)` 항목을 감지하여 원클릭으로 EasyDownload에 다운로드를 큐잉할 수 있도록 할 것.

### ⚠️ yt-dlp 타이틀 추출 시 stderr 파이프 오염 및 0 B / 100 B 진행률 멈춤 착각 버그 방지
- **실제 실수 및 원인**:
  1. **타이틀 추출 시 stderr 경고 오염**:
     - `HlsDownloader::GetVideoTitleWithYtDlp`에서 `si.hStdOutput`과 `si.hStdError`를 동일 파이프에 연결하여 실행함.
     - 최신 yt-dlp가 첫 줄에 출력한 `WARNING: [youtube] No supported JavaScript runtime could be found...`를 영상 제목으로 잘못 인식하여 파일명이 깨지거나 비정상적인 경로 문제로 다운로드가 즉시 실패함.
  2. **가짜 크기/속도로 인한 다운로드 멈춤 착각**:
     - `DownloadTask`에서 유튜브 작업 시 `m_totalBytes = 100`, `m_downloadedBytes = percent`로 하드코딩하고 속도를 `0 B/s`로 방치함.
     - 화면에 `크기: 0 B / 100 B (0.0%)`, `속도: 0 B/s`로 고정 표시되어 사용자가 "다운로드가 전혀 안 되고 멈췄다"고 극도로 오해하게 만듦.
  3. **FFmpeg 경로 누락**:
     - 최고 화질 포맷 병합(`--merge-output-format mp4`) 시 시스템 또는 Chocolatey에 설치된 `ffmpeg.exe` 경로를 명시하지 않아 병합 단계에서 멈추거나 대기함.
- **방지 원칙**:
  1. **stdout/stderr 완전 분리 및 순수 타이틀 획득**:
     - `cmd`에 `--no-warnings --print title` 옵션을 적용하고, `si.hStdError = INVALID_HANDLE_VALUE`로 설정하여 stderr 경고가 파이프에 일절 섞이지 않도록 차단할 것.
     - 읽어들인 제목에 `WARNING:`이나 `ERROR:`가 포함된 경우 즉시 필터링(Fallback)할 것.
  2. **FFmpeg 자동 탐지 및 `--ffmpeg-location` 전달**:
     - 실행 파일 경로, `tools` 폴더, Chocolatey 기본 설치 경로(`C:\ProgramData\chocolatey\bin`), 시스템 PATH에서 `ffmpeg.exe`를 자동 탐지(`FindFfmpegLocation`)하여 옵션으로 연동할 것.
  3. **실제 다운로드 크기 및 전송 속도 정밀 파싱**:
     - yt-dlp 표준 출력의 `[download] X.X% of X.XXMiB at X.XXMiB/s` 라인에서 전체 용량, 현재 다운로드량, 실시간 속도(bps)를 `ParseByteSizeHelper`로 정확히 환산하여 `m_downloadedBytes`, `m_totalBytes`, `m_currentSpeed`에 실시간 반영할 것.
     - 화면에 `크기: 15.2 MB / 128.5 MB (11.8%)`, `속도: 5.42 MB/s`, `남은 시간: 21초`가 정확하게 표시되도록 보장할 것.

### ⚡ yt-dlp 프로그램 구동 시 백그라운드 자동 업데이트 원칙
- **철칙**:
  - 유튜브는 스트리밍 추출 로직을 수시로 변경하므로 yt-dlp 버전이 구버전일 경우 다운로드가 차단될 수 있음.
  - 메인 프로그램 시작 시(`MainWindow::Create`) 분리된 백그라운드 스레드(`HlsDownloader::UpdateYtDlpInBackground`)를 통해 `yt-dlp.exe -U --no-warnings`를 조용히 실행(`SW_HIDE`, `CREATE_NO_WINDOW`)하여, 메인 UI 멈춤 없이 항상 최신 바이너리를 유지하도록 할 것.

### 🧹 메뉴 UI 간소화 및 환경설정 일원화 원칙
- 메인 메뉴바의 "도구(&T)" 메뉴는 불필요한 토글 항목(DPI 우회 활성화, Chrome 보안 DNS 설정)을 지우고 "크롬 확장 프로그램 설치 / 연동"과 "환경 설정..."만 깔끔하게 유지할 것.
- 모든 네트워크 및 우회 설정은 "환경 설정(SettingsDialog)"에서 일원화하여 관리하도록 유도할 것.

### 🗂️ 프로젝트 루트 디렉터리 무결성 유지 (테스트 파일 격리)
- 임시 테스트 코드(`test_*.cpp`, `dump_*.cpp`), 테스트 바이너리(`*.exe`), 잔여 오브젝트 파일(`*.obj`)은 절대 프로젝트 루트에 방치하지 말고 반드시 전용 임시 디렉터리(`tests/temp_scripts/` 등)로 격리하여 프로젝트 루트를 정갈하게 유지할 것.

### 🔤 Windows CLI 파이프 입출력 시 한글 깨짐(모지바케) 방지 (`--encoding utf-8`)
- **실제 실수 및 원인**:
  - `yt-dlp` 등 Python 기반 외부 CLI 도구를 C++ `CreateProcess` 파이프(`hStdOutput`)로 실행할 때, Windows 환경에서는 표준 출력이 기본적으로 시스템 OEM 코드페이지(CP949)로 출력되거나 뒤섞여 출력됨.
  - C++ 코드가 이를 `MultiByteToWideChar(CP_UTF8, ...)`로 디코딩하면서 한글 문자열이 모지바케(`BTS (źҳ) 'FAKE LOVE'`)로 깨져 비정상 파일명이 생성됨.
- **방지 원칙**:
  - 외부 도구 실행 인자에 **`--encoding utf-8`**을 필수로 명시하여 Windows 파이프에서도 표준 출력이 100% 온전한 UTF-8로 전송되도록 강제할 것.
  - 웹/브라우저 연동 JSON 파서(`ExtractJsonString`)에서도 `\uXXXX` 유니코드 이스케이프 시퀀스를 `wchar_t` 코드포인트로 완벽 디코딩 지원할 것.

### 🚫 크롬 확장 프로그램 스트림 스니퍼의 유튜브/구글비디오 청크 폭주(`videoplayback`) 배제 원칙
- **실제 현상 및 원인**:
  - `background.js`의 `onResponseStarted` 리스너에서 `url.includes("videoplayback")`을 비디오 스트림으로 감지함.
  - 유튜브 재생 중 브라우저가 수초마다 수백 번씩 요청하는 재생 버퍼 청크 조각(`googlevideo.com/videoplayback?range=...`)들이 개별 비디오로 오인되어 배지 카운트와 목록에 끊임없이 누적됨 (1, 2, 3... 50, 60 폭증).
  - 이 조각들은 단편 세그먼트이거나 토큰 만료로 다운로드도 되지 않는 무의미한 쓰레기 스트림임.
- **방지 원칙**:
  - `googlevideo.com`, `youtube.com`, `videoplayback`, `range=`, `sq=` 및 미디어 세그먼트 조각(`.ts`, `.m4s`) 요청은 백그라운드 스니퍼에서 **즉시 무시(`return`)**할 것.
  - 유튜브는 오직 탭 감지("YouTube 최고 화질 (1080p/4K)") 1개로만 단정하게 표시하여, 아무리 오래 켜두어도 감지 카운트가 폭증하지 않도록 보장할 것.

### 🏷️ 프로그램 윈도우 타이틀 간소화 원칙
- 메인 윈도우 제목 및 트레이 팁에 번잡한 부제("고속 분할 다운로드 가속기")를 중복 기재하지 않고, 공식 프로그램명인 **`EasyDownload`**로만 깔끔하고 단정하게 유지할 것.

### 🔄 유튜브/SPA 비디오 전환 시 화면 내 다운로드 주소 미갱신(캐시 잔존) 방지 원칙
- **실제 현상 및 원인**:
  - 유튜브는 다른 클립을 클릭할 때 페이지 전체를 새로고침하지 않고 자바스크립트(`pushState`, `yt-navigate-finish`)로 비디오 플레이어와 URL만 비동기 교체(SPA)함.
  - 브라우저 상단 확장 메뉴(팝업)는 열릴 때마다 브라우저 탭의 현재 주소(`activeTab.url`)를 직접 읽어오므로 갱신되었으나, 웹페이지 내에 삽입된 다운로드 아이콘(`content.js`)은 처음에 열었던 영상의 URL을 로컬 캐시(`detectedStreams[0]`)에 그대로 유지하고 있었음.
  - 다른 클립으로 이동해도 이전 영상 목록을 비우지 않아, 다운로드 아이콘을 눌렀을 때 이전 클립의 주소가 계속 다운로드 대상으로 전송되며 새로고침(F5)을 눌러야만 갱신되는 치명적인 사용자 경험 저하를 유발함.
- **방지 원칙**:
  1. **SPA 네비게이션 실시간 다중 감지 (이벤트 + 500ms 폴링)**:
     - `yt-navigate-finish`, `yt-page-data-updated`, `popstate` 이벤트와 함께 0.5초 주기 URL 폴링(`location.href !== lastYouTubeUrl`)을 상시 가동하여 비동기 클립 전환을 100% 포착할 것.
  2. **새 클립 전환 시 이전 영상 캐시 완전 리셋**:
     - 클립 변경 감지 즉시 `detectedStreams = []`로 이전 영상 주소를 완전히 비우고, 현재 활성 비디오의 `location.href`와 제목으로만 단독 재등록할 것.
     - 백그라운드(`background.js`)에도 `resetTabVideos` 메시지를 보내 탭 스트림 캐시를 상호 동기화할 것.
  3. **다운로드 아이콘 클릭(`openDropdown`) 시 실시간 URL 강제 동기화**:
     - 영상 위의 다운로드 아이콘을 클릭하는 순간, 현재 브라우저 주소(`location.href`)와 캐시된 URL을 즉시 대조하여 현재 재생 중인 클립의 최신 주소로 강제 갱신 후 다운로드 메뉴를 렌더링할 것.

### 🛡️ 관리자 권한(`requireAdministrator`) 프로그램의 Windows 자동 시작 차단 방지 원칙 (작업 스케줄러 필수)
- **실제 현상 및 원인**:
  - `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 레지스트리에 정상 등록되어 있음에도 불구하고, PC 재부팅(로그온) 시 프로그램이 전혀 실행되지 않음.
  - 원인: EasyDownload 등 커널 패킷 필터링 드라이버(WinDivert)를 사용하는 앱은 매니페스트에 **`requireAdministrator`**가 필수임. 그러나 Windows 보안 정책(UAC)상 일반 `Run` 레지스트리는 로그인 시 사용자 승인(UAC) 창을 띄울 수 없으므로, 관리자 권한이 선언된 바이너리의 실행을 100% 조용히 차단(무시)함.
- **방지 원칙**:
  1. **Windows 작업 스케줄러(`schtasks.exe`) 최고 권한 등록 필수**:
     - 관리자 권한 앱은 레지스트리 `Run` 키에만 의존하지 말고, 반드시 **작업 스케줄러에 최고 권한(`highest`) 및 로그온 시(`onlogon`) 옵션으로 등록**해야 함:
       `schtasks /create /tn "<프로그램명>AutoStart" /tr "\"<실행파일경로>\" --minimized" /sc onlogon /rl highest /f`
     - 이를 통해 부팅/로그온 시 UAC 팝업 없이 최고 권한으로 조용히 백그라운드/트레이 자동 시작을 완벽 보장할 것.
  2. **자동 시작 해제 시 양방향 삭제**:
     - `schtasks /delete /tn "<프로그램명>AutoStart" /f` 및 레지스트리 `Run` 키 동시 삭제.
  3. **앱 구동 시 자체 자동 보정**:
     - 프로그램 시작 시(`MainWindow::Create` / `Settings::SetAutoStartWithWindows`) 관리자 권한을 가진 메인 프로세스가 스케줄러 등록 상태를 검사하고 미등록 시 자체적으로 스케줄러 작업을 자동 생성하도록 구성할 것.### ⚠️ YouTube HLS/DASH 프래그먼트 파싱 시 0번 헤더(frag 0/N 100%) 오판 방지 및 진행률 왜곡 차단
- **실제 현상 및 실수**:
  - YouTube 쇼츠나 고화질 스트림 다운로드 시 yt-dlp가 첫 0.1초 동안 712바이트짜리 미디어 초기화 헤더(`[download] 100.0% of ~ 712.00B (frag 0/11)`)를 출력함.
  - 파서가 이 `100.0%`를 보고 비디오 전체가 끝난 것으로 오판하여 게이지를 즉시 90%로 올려버렸고, 다음 프래그먼트(`frag 1/11`)에서 수치가 `4.5%`로 급락하자 `lastRawPct >= 80 && pct < 25%` 조건에 걸려 오디오 스트림으로 영구 전환됨.
  - 이로 인해 다운로드가 시작되자마자 진행 창이 90%에 고정되어 끝날 때까지 90%에서만 머무는 치명적인 UI 버그 발생.
- **방지 원칙**:
  1. **초기화 프래그먼트(`frag 0/`) 명시적 무시**: `line.find("frag 0/") != std::string::npos`인 라인은 미디어 헤더이므로 진행률 및 누적 용량 계산에서 완전히 제외하여 0%부터 정상 출발하도록 보장할 것.
  2. **오디오/비디오 스트림 판별은 수치 급락 추정이 아닌 대상 파일 확장자로 엄격 판별**: `Destination:` 라인의 확장자(`.m4a`, `.opus` 등)를 통해 100% 명확히 판별하고, 임의의 퍼센트 하강 감지 로직을 절대 사용하지 말 것.
  3. **HLS 예상 용량 물결표(`~`) 스킵**: `of ~ 23.61MiB`에서 `~` 문자를 스킵하여 HLS 전체 용량 파싱 실패(0바이트 반환)를 방지할 것.

### ⚠️ UI 용어 충돌 및 불필요한 레거시 설정으로 인한 사용자 혼선 방지 원칙 (동시 다운로드 vs 분할 가속 연결)
- **실제 현상 및 실수**:
  - 엔진 설정(Tab 2)에 실제 작동하지 않는 레거시 항목인 `동시 다운로드 파일 수 제한: 3`이 그대로 남아 있었고, 진행 창(`DownloadProgressDialog`)에서도 청크 연결 수를 `동시 다운로드: N개`로 표기함.
  - 사용자는 "최대 12개까지 동적으로 가속된다더니 왜 설정에는 3개라고 적혀 있지?"라며 동적 스마트 가속 기능과 설정 항목 간에 심각한 혼선과 불신을 겪음.
- **방지 원칙**:
  1. 실제 기능과 부합하지 않거나 작동하지 않는 레거시 설정 항목은 UI에 남겨두지 말고 즉시 완전히 제거할 것.
  2. '동시 실행 파일 수'와 '단일 파일의 분할 청크 연결 수'는 용어가 겹치지 않도록 **`분할 연결: N개 (최대 12개)`**로 명확하게 차별화 표기할 것.

### ⚠️ 적응형 연결 증설 시 새 연결의 유효 수신 검증 및 서버 동시 접속 차단 감지 원칙
- **실제 현상 및 원인**:
  - 서버가 IP당 동시 접속을 1~2개로 제한하는 환경에서, 3번째 연결 시도 시 서버가 `HTTP 429 / 403 / 503` 또는 소켓 리셋으로 거부하여 새 연결이 0바이트 상태로 실패함.
  - 엔진이 이 속도 미증가(정체)를 "현재 속도가 부족하니 연결을 더 늘려야 한다"고 잘못 해석하여, 실제 다운로드를 못 받는데도 12개까지 무의미하게 실패 연결을 계속 쪼개며 증설하는 치명적 피드백 루프 발생.
- **방지 원칙**:
  1. **절대 속도(+300KB/s) 하한선 배제 및 새 워커의 실제 수신 여부(`bytesRead > 0`) 검증**:
     - 10KB/s~50KB/s로 연결당 속도가 제한된 저속/해외 서버에서는 12개 다중 연결 증설이 필수적이므로 임의의 절대 속도 증가 기준을 두지 말 것.
     - 오직 **새로 투입된 연결이 실제로 데이터를 1바이트라도 정상 수신하고 있는지**를 평가하여, 10KB/s라도 정상 수신 중이면 12개까지 거침없이 가속을 허용할 것.
  2. **서버 동시 접속 제한(`HTTP 429/403/503`) 또는 0바이트 수신 시 즉시 증설 영구 중단**:
     - 새 워커가 평가 기간(4초) 동안 데이터를 전혀 받지 못하거나 서버 차단 코드를 수신하면, 서버의 동시 접속 한계에 도달한 것으로 확정하고 **추가 연결 증설 시도를 즉시 영구 중단(`splitHalted = true`)**할 것.
  3. **청크 동적 분할 시 기존 활성 워커의 실시간 종료 지점 동기화 (`DynamicEndByte`)**:
     - 청크를 반으로 쪼갤 때 기존 워커의 종료 오프셋을 `std::atomic<int64_t>`로 실시간 갱신하여, 기존 워커가 `splitPoint - 1`에서 즉시 다운로드를 멈추고 새 워커에게 뒷부분을 넘겨주도록 하여 중복 데이터 수신 및 서버 연결 충돌을 원천 차단할 것.

### 🌐 통신사 DNS 오염(DNS Poisoning) 우회 및 GoodbyeDPI -5 규격 완벽 일치 원칙
- **실제 현상 및 원인**:
  - `mrjav.net` 등 KCSC 차단 사이트 접속 시, 오리지널 GoodbyeDPI(`-5 --dns-addr 77.88.8.8 --dns-port 1253`)는 첫 클릭 시 0초 만에 바로 열리는 반면, EasyDownload의 DPI 우회 기능은 사이트가 바로 열리지 않고 수차례 새로고침(F5)을 해야만 열리는 심각한 성능 격차가 발생함.
  - **원인 분석**:
    1. **UDP 53 DNS 리다이렉션 누락**: 국내 통신사(KT/SK/LG)는 차단 사이트에 대해 UDP 53 DNS 질의를 가로채어 가짜 IP를 반환하거나 응답을 유실시킴. GoodbyeDPI는 WinDivert로 UDP 53 패킷을 가로채어 비표준 포트인 `77.88.8.8:1253`으로 전송하여 감시를 100% 회피함. 반면 EasyDownload는 UDP 53을 처리하지 않고 크롬 DoH 레지스트리에만 의존하여 윈도우 기본 DNS가 오염된 채 방치됨.
    2. **Windows DNS 캐시 플러시 부재**: 프로그램 시작 전 접속 시도로 인해 PC의 Windows DNS 리졸버에 저장된 오염/실패 캐시를 비우지 않아, TTL이 만료될 때까지 F5를 반복해야 했음.
    3. **비표준 분할 오프셋 및 1ms 지연**: 도메인 중간(`sniOffset + 2`) 분할 및 `sleep_for(1ms)`로 인해 DPI 장비가 TLS 헤더를 포착하거나 패킷 루프에 지연이 발생함.
- **방지 원칙**:
  1. **WinDivert 기반 UDP 53 DNS 양방향 리다이렉션 필수 구현**:
     - WinDivert 필터에 `(outbound && udp.DstPort == 53)` 및 `(inbound && udp.SrcPort == 1253)`를 반드시 포함할 것.
     - 아웃바운드 UDP 53 질의 인입 시 클라이언트 주소/포트를 키로 원본 DNS 목적지를 트래커에 기록하고, 패킷의 목적지를 안전 비표준 DNS(`77.88.8.8:1253` / IPv6 `2a02:6b8::feed:0ff:1253`)로 변조 후 체크섬을 재계산하여 전송할 것.
     - 인바운드 UDP 1253 응답 인입 시 트래커를 조회하여 소스 IP를 원래의 DNS 주소로, 소스 포트를 53으로 완벽 복원하여 체크섬 재계산 후 윈도우에 전달할 것.
  2. **DPI 엔진 기동 시 Windows DNS 캐시 즉시 플러시 (`DnsFlushResolverCache`)**:
     - `DpiBypassManager::Start()` 호출 즉시 `dnsapi.dll`의 `DnsFlushResolverCache()`를 호출하여 PC에 남아있던 오염된 DNS 캐시를 0초 만에 완전히 날려버릴 것.
  3. **GoodbyeDPI -5 표준 규격 준수 (TLS 2바이트 역순 분할 & 0ms 지연)**:
     - TLS ClientHello 분할 시 고정 2바이트(`fragSize = 2`)로 앞부분(`0x16 0x03`)과 뒷부분을 분할하고, 뒷부분 조각을 먼저 전송(Reverse Fragmentation)하여 통신사 DPI의 TLS 핸드셰이크 인식을 원천 무력화할 것.
     - 패킷 송출 사이에 임의의 `sleep_for(1ms)`를 일절 두지 말고 즉시 연속 전송하여 레이턴시를 0ms로 유지할 것.

### 🛑 DPI 패킷 엔진의 '자체 반쪽짜리 재구현' 절대 금지 및 GoodbyeDPI 원본 C 코어 네이티브 인프로세스(In-Process) 탑재 원칙
- **실제 실수 및 안일한 태도**:
  - 공식 소스코드가 완벽하게 검증되어 있는 GoodbyeDPI의 핵심 엔진을 프로젝트에 네이티브로 직접 이식하지 않고, 복잡한 커널 패킷 조작 로직(WinDivert 필터 분리, `WINDIVERT_FLAG_DROP` 전용 핸들 분리, Inbound SYN+ACK TTL 추적 및 삭제 타이밍, `max-payload` 파싱 필터 등)을 자체 C++ 루프로 어설프게 흉내 내어 구현함.
  - 그 결과 최초 접속만 성공하고 후속 연결에서는 커널 소켓 리셋(`curl: (35) Recv failure: Connection was reset`)이 반복 발생하여 사용자가 브라우저를 수차례 새로고침해야만 사이트가 열리는 치명적인 결함과 사용자 불만을 유발함.
  - 사용자가 "goodbye dpi 코드가 있는거 아니야? 코드 똑같이 복사한거 아니야?", "실행 파일을 그대로 가져온다는 말이야? 소스를 가져오는게 아니고? 왜 자꾸 이래?"라고 엄중히 질타한 뒤에야 공식 C 소스를 이식하는 수동적인 태도를 보임.
- **방지 원칙**:
  1. **검증된 고도화 커널 엔진의 원본 C 소스 직접 통합(In-Process Native Integration)**:
     - WinDivert 기반 패킷 조작, DPI 차단 우회 등 미세한 프로토콜 타이밍과 상태 관리가 생명인 영역은 어설픈 자체 재구현을 철저히 배제하고, 공식 검증된 원본 C 소스코드(`goodbyedpi_orig.c`, `ttltrack.c`, `fakepackets.c`, `dnsredir.c`, `blackwhitelist.c` 등)를 그대로 프로젝트 소스 트리에 편입하여 컴파일할 것.
  2. **외부 보조 프로세스 스폰 배제 및 스레드 래퍼(`goodbyedpi_runner.c`) 구축**:
     - 외부 `goodbyedpi.exe`를 보조 프로세스로 띄우는 꼼수를 쓰지 않고, 원본 C 소스를 인프로세스 워커 스레드용 래퍼 함수(`RunGoodbyeDPI(argc, argv, &m_stopFlag)`)로 변환하여 메인 바이너리(`easydownload.exe`) 내에서 네이티브로 단일 실행되도록 할 것.
     - 종료 시에는 `StopGoodbyeDPI()`를 통해 모든 활성 WinDivert 핸들에 `WinDivertShutdown(h, WINDIVERT_SHUTDOWN_BOTH)`을 호출하여, 블로킹되어 있던 `WinDivertRecv`를 0초 만에 깨우고 스레드를 안전하게 조인(`join()`)시킬 것.
  3. **MSVC 빌드 환경 완결성 보장**:
     - MSVC에서는 `<winsock2.h>`를 `<windows.h>`보다 무조건 먼저 인클루드하여 Windows SDK 충돌을 방어할 것.
     - POSIX 종속적인 `<unistd.h>`, `<getopt.h>`는 프로젝트 내 경량 `getopt_long` 구현(`utils/getopt.c`)으로 대체하고, `/sdl` 검사를 통과하도록 로컬 포인터(`host_addr = NULL` 등)를 철저히 초기화할 것.
     - `_strdup` 사용 및 `blackwhitelist.c` 내 `_CRT_SECURE_NO_WARNINGS` 선언으로 MSVC C4996 경고를 원천 차단하여 **경고 0개, 오류 0개**의 무결점 네이티브 바이너리를 완성할 것.





### 🎬 위장된 HLS 스트림(.txt 플레이리스트, .png 세그먼트) 및 동적 플레이어(XOR 암호화) 자동 추출/다운로드 원칙
- **실제 현상 및 실수**:
  - `sextb.net` 등 일부 스트리밍 사이트는 광고 차단 및 비디오 스니퍼를 회피하기 위해 다음과 같은 고도화된 위장 기법을 사용함:
    1. 메인 페이지에서 iframe(`/e/<slug>`)을 로드하고, 내부에서 `/ajax/player` 호출 후 응답(`player_enc`)을 클라이언트 단에서 Base64 디코딩 및 XOR 복호화(`pk` 키)하여 3rd-party 플레이어(`f4scdn.com`, `hglink.to`, `streamtape.net` 등)를 동적 주입함.
    2. 플레이어는 `/api/play/<id>?r=...` 엔드포인트를 호출하여 HLS 플레이리스트를 받는데, URL 확장자를 `.m3u8` 대신 `.txt`(`playlist.txt`, `index.txt`, `master.txt`)로 속이고 `Content-Type: text/plain`으로 반환함.
    3. HLS 세그먼트 청크들 역시 확장자를 `.png`(`seg_00000.png`)로 위장함 (실제 데이터는 `0x47` 싱크 바이트로 시작하는 순수 MPEG-TS 스트림).
    4. CDN 서버는 `Referer` 헤더(`https://f4scdn.com/` 또는 `https://sextb.net/`)가 없으면 `403 Forbidden`을 반환함.
  - 기존 확장 프로그램과 데스크톱 앱은 오직 `.m3u8` 확장자나 `application/x-mpegurl` MIME 타입만을 HLS 스트림으로 간주하여 감지 및 다운로드가 전혀 동작하지 않음.
- **방지 원칙**:
  1. **확장 프로그램 스니퍼의 위장 플레이리스트 및 플레이어 API 감지 확장**:
     - `background.js`의 `webRequest` 감시 대상에 `/api/play/`, `/player/api/` 및 `.txt` 기반 플레이리스트(`playlist.txt`, `index.txt`, `master.txt`)를 포함할 것.
     - 본문 분석 시 `#EXTM3U` 및 `#EXT-X-STREAM-INF` 또는 `#EXTINF:`가 포함된 경우 Content-Type과 확장자에 상관없이 HLS 스트림으로 정확히 인식할 것.
     - 캡처된 스트림 정보에 `Referer`와 `Origin`을 반드시 바인딩하여 데스크톱 앱에 전달할 것.
  2. **데스크톱 네이티브 Extractor (`SextbExtractor`) 내장**:
     - 사용자가 브라우저 확장 없이 데스크톱 앱의 'URL 추가' 창에 웹페이지 주소(`https://sextb.net/...`)를 직접 입력하더라도, C++ 네이티브 `SextbExtractor`가 자동으로 `/e/<slug>` 파싱 ➡️ `/ajax/player` 호출 ➡️ XOR 복호화 ➡️ 플레이어 iframe 추출을 원스톱으로 수행할 것.
     - 특히 최신 `hglink.to` / `hgcloud.to` 플레이어로 전환된 경우, 목적지 플레이어인 `hanerix.com` 등으로 전환하여 Dean Edwards 압축 패킹 JS(`eval(function(p,a,c,k,e,d)...)`)를 C++ 네이티브 Base36/62 토큰 역치환 알고리즘으로 직접 언패킹한 뒤, `master.m3u8` 스트림 URL과 영상 제목을 0.3초 만에 무광고 자동 추출하도록 보장할 것.
  3. **HLS 다운로더의 위장 세그먼트(.png) 및 Referer 무결성 보장**:
     - 위장 플레이리스트 URL(`playlist.txt` 등)이 주입되더라도 `m_isHls = true`로 강제 지정하고, 세그먼트 확장자가 `.png`이더라도 MPEG-TS 바이너리 그대로 병합하도록 구성할 것.
     - WinHTTP 다운로드 요청 시 `Referer` 헤더를 반드시 동봉하여 CDN 403 차단을 원천 방어할 것.


### 📺 동영상 스트림 감지 시 플레이타임(재생 시간) 및 영상 크기(해상도) 실시간 보강 및 UI 렌더링 패턴
- **배경 및 원칙**:
  - 웹 비디오 스니퍼(`background.js`)는 네트워크 패킷(M3U8 플레이리스트 헤더 등)만으로는 정확한 영상 길이(초)나 비디오 태그의 렌더링 해상도를 온전히 파악하기 어렵거나 지연될 수 있음.
  - **HLS 스트림 재생 시간 산출**:
    - `#EXTINF` 세그먼트 항목의 부동소수점 길이 값을 합산(`totalDuration`)하여 초 단위 총 재생 시간을 계산하고, `formatDuration`(시:분:초 / 분:초)으로 변환하여 메타데이터에 보존할 것.
  - **DOM 비디오 엘리먼트 실시간 보강 (Enrichment)**:
    - 웹페이지 내 `<video>` 태그의 `duration`, `videoWidth`, `videoHeight` 및 `loadedmetadata`, `canplay`, `playing`, `timeupdate` 미디어 이벤트를 감지하여, 감지된 스트림 URL과 실시간 매칭해 메타데이터를 즉시 보강할 것.
    - 다운로드 팝업(`openDropdown`)을 여는 시점에도 DOM 스캔(`enrichStreamsFromDOM`)을 즉각 수행하여 사용자가 팝업을 클릭했을 때 항상 최신의 정확한 재생 시간과 해상도가 노출되도록 할 것.
  - **UI 메타 뱃지(Pill) 정갈한 배치**:
    - 단순 텍스트 나열 대신 화질 뱃지(`[1080p]`, `[720p]`), 해상도(`📐 1920×1080`), 재생 시간(`⏱ 12:34`), 파일 크기(`💾 250 MB`)를 세련된 뱃지 태그 형태로 배치하고, 정보가 없는 스트림은 존재하는 항목만 자연스럽게 표시되도록 예외 처리할 것.

### 🎬 토큰 인증형 fMP4 HLS 스트림(av01.media 등) 다운로드 실패(403 Forbidden) 및 SPA 동적 토큰 상속 원칙
- **실제 현상 및 원인**:
  - `av01.media` / `av01.tv` 등 최신 SPA 스트리밍 사이트는 클라이언트 사이드에서 Geo IP 검증(`geo.js`) ➡️ CDN Access API(`cdn-access`)를 거쳐 획득한 단기 유효 JWT `access_token`을 플레이어 커스텀 로더가 동적으로 주입함.
  - 플레이리스트 내부의 세그먼트 URL(`.m4s`) 및 초기화 세그먼트(`#EXT-X-MAP:URI="...init.mp4"`)에는 토큰 쿼리 스트링이 노출되어 있지 않아, 다운로더가 플레이리스트 원문 URL 그대로 요청할 경우 `403 Forbidden` 차단 발생.
  - 또한 Chrome 확장에서 Master M3U8로부터 서브 플레이리스트 상대 경로(Relative URL)를 해석할 때 브라우저 `new URL()` 표준 동작상 베이스 URL의 쿼리 스트링(`?access_token=...`)이 탈락(Drop)되어 세부 화질 요청 시 403 차단이 발생하는 결함 유발.
- **방지 원칙**:
  1. **M3U8 파서의 쿼리 파라미터 자동 상속(Query Inheritance)**:
     - `HlsDownloader`에서 플레이리스트 URL에 인증 토큰(`access_token`, `token`, `sig`, `auth`, `expires`)이 포함되어 있고, 파싱된 초기화 세그먼트(`#EXT-X-MAP`)나 개별 미디어 세그먼트(`.m4s`, `.ts`) URL에 토큰이 누락되어 있다면 부모 플레이리스트의 인증 쿼리 문자열을 자동으로 덧붙여(`AppendAuthQuery`) 전송할 것.
     - fMP4 스트림은 `init_segment.mp4`를 가장 먼저 기록한 후 순차적으로 `.m4s` 조각들을 이어붙여 완벽한 `.mp4` 단일 영상으로 완성할 것.
  2. **Chrome 확장의 상대 경로 해석 시 Auth 쿼리 보존 및 화질 프로빙**:
     - `new URL(variantRelative, masterUrl)` 후 `masterUrl`에 쿼리가 존재할 경우 자식 URL의 searchParams로 자동 복제/전달하여 화질 프로빙 및 다운로드 요청 시 토큰 유실을 방지할 것.
     - 서브 화질명 패턴(`-sv`, `-f`) 감지 시 상위 `master.m3u8` 프로빙으로 1080p, 720p, 360p 전 화질 목록을 수집하도록 연동할 것.
  3. **C++ 네이티브 `Av01Extractor` 구축**:
     - 데스크톱 앱 '새 다운로드'에 `av01.media` / `av01.tv` 주소를 직접 붙여넣었을 때도, C++ 네이티브로 비디오 ID 추출 ➡️ 메타데이터 API 조회(`title_translations.ko` 한국어 번역 제목 + `dvd_id` 품번 조합: `[품번] 제목.mp4`) ➡️ `geo.js` ➡️ `cdn-access` JWT 획득 ➡️ `master.m3u8` 최상위 화질(1080p) 자동 선택 및 스트림 생성 파이프라인을 원스톱으로 완결할 것.

### 🛑 `HttpEngine::DownloadBuffer` 매개변수 순서 혼동으로 인한 기형 HTTP 헤더(`Cookie: User-Agent: ...`) 및 전송 거부 방지
- **실제 실수**:
  - `HttpEngine::DownloadBuffer(url, referer, cookies, outData, abortFlag, customHeaders)`의 시그니처에서 3번째 인자가 `cookies`이고 6번째 인자가 `customHeaders`임에도, 신규 `Av01Extractor.cpp` 구현 시 `customHeaders`를 3번째 인자 자리에 넘겨 호출함 (`DownloadBuffer(geoUrl, defaultReferer, customHeaders, geoJson, abortFlag)`).
  - 이로 인해 내부적으로 `Cookie: User-Agent: Mozilla/5.0 ...\r\n\r\n`이라는 치명적인 이중 개행 기형 HTTP 헤더가 조합되었고, WinHTTP가 `ERROR_WINHTTP_INVALID_HEADER`로 전송을 거부하거나 대상 CDN 서버가 즉시 `400 Bad Request`를 반환하여 사용자가 앱에서 URL을 입력했을 때 `av01.media 동영상 스트림 추출 실패` 오류를 발생시킴.
- **방지 원칙**:
  1. `HttpEngine::DownloadBuffer` 호출 시 쿠키가 없는 일반 API 호출은 반드시 3번째 인자에 명시적 빈 문자열(`L""`)을 넘길 것 (`DownloadBuffer(url, referer, L"", outData, abortFlag)`).
  2. `DEFAULT_USER_AGENT`는 이미 WinHTTP 세션 레벨에서 최신 Chrome UA로 자동 설정되므로, 불필요하게 커스텀 User-Agent 헤더를 개별 호출마다 중복으로 만들어 넘기지 말 것.
  3. `HttpEngine::DownloadBuffer` 내부에서 `av01` / `iw01.xyz` 요청 시 CDN 검증에 필요한 `Origin: https://www.av01.media` 헤더를 기본 장착하여 인프라 레벨에서 호출 누락을 원천 방어할 것.
  4. 웹페이지 URL 파싱 시 취약한 `std::wregex` 대신 직관적이고 결함 없는 문자열 인덱스 탐색(`/video/` 및 `/videos/`)을 사용하여 파싱 실패 예외를 사전 차단할 것.

### 🛑 HLS 스트림 다운로드 도중 중단 방지: 임시 파일 삭제 금지, 세그먼트 디스크 캐시 기반 무손실 이어받기(`Resume`) 및 WinHTTP 수신 타임아웃(60s) 원칙
- **실제 실수**:
  - HLS 스트림 다운로드 도중 네트워크 지연이나 CDN 일시 버퍼링으로 단 1개의 세그먼트가 3회 재시도(0.4초 간격) 내에 실패하면, `HlsDownloader`가 `workerFailed = true`를 띄우고 지금까지 수신한 수백 개의 세그먼트 파일(`.tmp`)을 `DeleteFileW`로 모두 강제 삭제함.
  - 이로 인해 사용자가 수 기가바이트의 영상을 다운로드받다가 중단되었을 때, 지금까지 받은 데이터가 전부 유실되고 'HLS 스트림 다운로드 실패' 에러와 함께 처음부터 다시 다운로드해야 하는 치명적인 낭비와 결함을 초래함.
  - 또한 `HttpEngine::DownloadBuffer`의 수신 타임아웃이 15초(`15,000ms`)로 너무 짧아, 1080p 고화질 5MB 대용량 세그먼트 다운로드 시 8개 스레드가 회선을 공유하는 환경에서 15초를 초과하여 타임아웃으로 세그먼트가 드롭되는 현상이 발생함.
- **방지 원칙**:
  1. **HLS 세그먼트 캐시 디렉터리(`targetFilePath + L".hls_parts"`) 및 무손실 이어받기 보장**:
     - 임의의 임시 폴더 대신 대상 파일명 기반 고정 캐시 디렉터리를 생성하고, 이미 디스크에 정상 수신된 세그먼트(`fileSize > 0`)는 실행 시 사전 스캔하여 즉시 완료 처리(`Skip`)할 것.
     - 다운로드 중단이나 일시정지, 오류 발생 시 **이미 수신된 세그먼트 파일을 절대로 삭제하지 말고 보존**할 것.
     - 사용자가 '재시작'을 누르면 즉시 이전 진행 지점부터 세그먼트를 이어서 다운로드하도록 보장할 것.
     - 캐시 디렉터리는 오직 최종 타겟 `.mp4` 파일로 100% 무손실 병합이 완료되었을 때에만 안전하게 삭제할 것.
  2. **WinHTTP 수신 타임아웃 상향(60초) 및 버퍼 확대(64KB)**:
     - 대용량 세그먼트 수신 시 네트워크 변동을 견딜 수 있도록 `WinHttpSetTimeouts`의 수신 타임아웃을 최소 60초(`60,000ms`)로 상향할 것.
     - `WinHttpReadData`의 읽기 버퍼를 64KB로 확대하고, 읽기 중 소켓 오류(`readError`)를 정확히 감지하여 재시도 루프로 넘길 것.
  3. **충분한 재시도 횟수(6회) 및 지수 백오프**:
     - 개별 세그먼트 수신 실패 시 최소 6회 재시도 루프와 1초, 2초, 3초, 4초... 지수 백오프 대기를 부여하여 일시적인 CDN 혼잡을 100% 자가 복구하도록 구성할 것.




### 🛑 대용량 HLS 멀티스레드 세그먼트 다운로드 무중단 지속 및 실시간 토큰 핫 리프레시(Hot-Reload) 원칙
- **실제 실수 및 문제**:
  - `av01.media` / `iw01.xyz`와 같이 Cloudflare CDN 기반의 대용량 fMP4(약 3.5GB, 1065개 세그먼트)를 다운로드하는 도중, 약 695MB(19.3%, 약 210개 세그먼트) 지점에서 단 1개의 세그먼트가 Cloudflare 연결 끊김(`connection: close`)이나 네트워크 지연으로 6회 시도 실패하자마자 전역 플래그 `workerFailed = true`를 켜버림.
  - 이로 인해 **정상적으로 50MB/s 이상으로 고속 다운로드 중이던 나머지 7개 워커까지 전부 즉시 루프를 탈출하고 다운로드가 중단**되는 치명적인 조기 전역 폭사가 발생함.
  - 또한 다운로드 도중 단기 JWT `access_token`이 만료되거나 401/403이 발생했을 때 다운로더가 새 토큰을 갱신하지 않고 만료된 URL로만 반복 요청하다 실패함.
  - 더욱이 첫 실행 후 `m_url`이 `customers.iw01.xyz/...`로 치환되었는데, `Av01Extractor::IsSupported`가 `iw01.xyz` 도메인을 인식하지 않아 사용자가 "다시 시도" 버튼을 눌렀을 때 새 토큰 재발급 없이 이전의 만료된 URL로 다시 시작되어 즉시 멈추는 결함을 유발함.
  - 캐시 재개 시에도 첫 번째 워커(0번)만 진행률을 보고하여 UI 세그먼트 바의 1, 2번 블록만 파랗게 차고 3~8번 블록이 0으로 노출되는 시각적 불일치가 발생함.
- **방지 원칙**:
  1. **단일 세그먼트 실패 시 전역 워커 종료(`workerFailed`) 절대 금지 및 격리 재시도 큐(`retryQueue`) 운용**:
     - 1개 세그먼트가 일시 실패하더라도 절대 전체 워커를 종료시키지 말 것.
     - 실패한 세그먼트 인덱스를 스레드 안전한 `retryQueue`에 격리 등록하고, 해당 워커는 즉시 다음 세그먼트로 이동하여 다운로드를 계속 진행할 것.
     - 8개 워커가 기본 할당 슬라이스를 소진한 후, `retryQueue`에 남은 조각들을 순차적으로 분담하여 최대 8회 지수 백오프(1초..8초)로 끝까지 회수하도록 보장할 것.
  2. **실시간 토큰 핫 리프레시(TokenRefreshCallback) 연동**:
     - `HlsDownloader`에 토큰 갱신 콜백(`tokenRefresher`)을 주입하여, 세그먼트 요청 중 HTTP 401/403 감지 또는 세그먼트 반복 실패 시 `Av01Extractor::FetchFreshAccessToken`을 호출해 즉각 새로운 JWT를 발급받을 것.
     - 새 토큰 발급 즉시 스레드 동기화 락(`tokenMutex`)을 통해 현재 작업 중인 모든 세그먼트의 요청 URL 쿼리를 실시간 치환(`ReplaceOrAppendToken`)하여 1바이트의 끊김도 없이 무중단 연속 수신을 완결할 것.
  3. **`iw01.xyz` 도메인 지원 및 `DownloadTask` 원본 URL(`m_originalUrl`) 영속화**:
     - `Av01Extractor::IsSupported`에 `iw01.xyz`를 필수 포함하여 스트림 URL 상태에서도 AV01 영상임을 즉시 식별할 것.
     - `DownloadTask`에 `m_originalUrl`을 보존하여 언제든 "다시 시도"를 누르면 신선한 스트림 URL을 재추출하여 이어받기 완결.
  4. **M3U8 쿼리 파라미터 무조건 상속**:
     - 특정 키워드 필터링을 제거하고 플레이리스트 URL의 모든 쿼리 파라미터(`hb=`, `access_token=`, `sign=` 등)를 하위 세그먼트로 100% 안전하게 전파할 것.
  5. **캐시 재개 시 8개 워커 전체 세그먼트 블록 진행률 초기화 콜백 완결**:
     - `.hls_parts` 캐시 재개 시 8개 워커 전체에 대해 `sliceCompleted[w]`를 순회 보고하여 UI 세그먼트 바에 이미 받은 진행률이 즉시 정확하게 시각화되도록 할 것.


### 🛑 작업 영속화(tasks.dat) 파일 경로 내 공백(Whitespace) 분할 버그로 인한 재시작 시 작업 목록 증발 방지 원칙
- **실제 실수 및 문제**:
  - `DownloadManager::LoadTasks()`에서 `tasks.dat`로부터 다운로드 작업 정보를 복원할 때 `in >> urlStr >> pathStr >> parts >> statusInt` 스트림 추출 연산자를 사용함.
  - C++ 스트림 추출기(`>>`)는 공백(스페이스)을 단어 구분자로 처리하므로, 사용자의 저장 폴더명이나 파일명에 띄어쓰기가 포함된 경우(`새 폴더 (2)\SNOS-050-lada 【LADA 모자이크 파괴】...`) 경로의 첫 단어(`F:\downloads\새`)까지만 읽고 중단됨.
  - 뒤이어 오는 `in >> parts`가 숫자가 아닌 문자열(`폴더`)을 읽으려다 `std::ios::failbit` 에러를 발생시켜 파싱이 즉시 중단되었고, 그 결과 작업 목록이 메모리에 하나도 적재되지 못해 UI에서 다운로드 목록이 통째로 증발(빈 화면)함.
  - 나아가 앱 종료 시 `Shutdown()`이 빈 메모리 목록(`0`)으로 `tasks.dat`를 덮어써 사용자의 다운로드 작업이 완전히 유실되는 치명적 사고를 초래함.
- **방지 원칙**:
  1. **한 줄 전체 읽기(`std::getline`) 강제**:
     - 파일 경로, URL, 옵션 등 텍스트 기반 영속화 파일 읽기에는 절대 `operator>>`를 쓰지 말고 반드시 `std::getline(in, line)`을 사용하여 개행(`\n`) 기준으로 한 줄 전체를 온전히 읽어들일 것.
     - 읽어들인 문자열은 `\r`, trailing whitespace를 안전하게 trim한 후 변환할 것.
  2. **재시작 복원 작업의 디스크 캐시(`.hls_parts`) 자동 연동(`SetLoadedState`)**:
     - 재시작 후 복원된 작업에 대해 저장 경로에 `.hls_parts` 캐시 디렉터리가 존재하는지 검사하고, 이미 받아둔 세그먼트 파일들의 바이트 합계를 즉시 산출하여 `m_downloadedBytes`에 반영할 것.
     - 상태를 `TaskStatus::Paused(중단됨)`로 설정하여 사용자가 메인 창에서 더블클릭하거나 "시작/재시작" 버튼을 누르면 즉시 이전 진행 지점부터 이어받도록 완벽히 복원할 것.

---

### 🛑 다운로드 작업 삭제 시 UI 스레드 동기 대기(`m_mainThread.join()`)로 인한 UI 프리징 방지 원칙 (0ms 무지연 백그라운드 삭제)
- **실제 실수 및 문제**:
  - 사용자가 다운로드 진행 중인 작업을 리스트에서 삭제할 때, `MainWindow::OnDeleteSelected()`(UI 메인 스레드) ➡️ `DownloadManager::DeleteTask()` ➡️ `target->Cancel()` ➡️ `m_mainThread.join()` ➡️ `for (auto& t : m_workerThreads) t.join();`이 동기식으로 호출됨.
  - 최대 12개의 워커 스레드가 WinHTTP 네트워크 소켓 함수(`WinHttpReceiveResponse`, `WinHttpReadData`) 내부에서 타임아웃(15~60초)이나 응답 대기 중인 상태에서 UI 스레드가 `join()`으로 묶여버림.
  - 이로 인해 프로그램 창 전체가 수 초간 먹통(응답 없음, 윈도우 버벅임)이 되며 삭제 반응이 극도로 지연되는 치명적 UX 결함 발생.
- **방지 원칙 (0ms 비동기 분리 소멸 파이프라인)**:
  1. **UI 및 작업 목록 즉시 분리**: `DeleteTask(id)` 호출 즉시 작업 목록(`m_tasks`)에서 해당 작업을 분리(`erase`)하고, 변경 이벤트를 발생시켜 UI 리스트뷰에서 0ms 만에 해당 행이 즉각 사라지도록 처리할 것.
  2. **백그라운드 스레드 위임(`std::thread(...).detach()`)**: 실제 작업 중단 플래그 설정(`target->Cancel()`), 소켓 및 스레드 종료 대기(`target->WaitForExit()`), 물리 디스크 파일 삭제는 UI 스레드가 아닌 **독립 백그라운드 스레드로 넘겨 뒤에서 조용히 정리**되도록 전면 비동기화할 것.

---

### 🔒 멀티스레드 환경에서 UI 주기 갱신(`WM_TIMER`)과 워커 스레드 간 문자열 재할당 경합으로 인한 간헐적 크래시(`0xC0000005 Access Violation`) 방지 원칙
- **실제 실수 및 문제**:
  - UI 메인 스레드는 `WM_TIMER`에 의해 250ms마다 모든 작업의 `t->GetFilename()`, `t->GetUrl()`을 호출하여 리스트뷰를 갱신함.
  - 동시에 백그라운드 워커 스레드는 리디렉션이나 스트림 추출 완료 시 `m_filename = realTitle + L".mp4"`, `m_url = finalUrl`과 같이 문자열을 수정함.
  - `std::wstring`은 문자열 길이가 늘어날 때 내부 힙 버퍼를 재할당(Free 후 New)하는데, UI 스레드가 이전 버퍼 포인터를 읽는 순간 메모리가 해제되면서 **`0xC0000005 (Access Violation)` 메모리 참조 위반으로 프로세스가 간헐적으로 의문사**하는 현상 발생.
- **방지 원칙**:
  1. `DownloadTask`의 모든 문자열(`m_url`, `m_filename`, `m_savePath`, `m_errorMessage`, `m_completedAt`, `m_dependsOnId` 등) 접근은 전용 메타데이터 뮤텍스(`m_metaMutex`)를 통해 상호 배제(Lock) 보호하고 복사본을 반환할 것.
  2. `m_status`와 `m_totalBytes`는 `std::atomic<TaskStatus>`, `std::atomic<int64_t>`로 선언하여 스레드 간 동시 읽기/쓰기 시 원자성을 100% 보장할 것.
  3. `main.cpp` 최상단에 `SetUnhandledExceptionFilter`를 등록하여 예기치 못한 비정상 종료를 보호 모드로 안전하게 방어할 것.

---

### 🔗 대량 본문 텍스트 일괄 링크 자동 추출 및 순차 다운로드 큐잉(`m_dependsOnId`) 패턴
- **요구사항**: 사용자가 웹페이지나 커뮤니티에서 복사한 마크다운/일반 텍스트(예: `Send:[Part.1](URL)... 1Fichier:[Part.1]...`)를 붙여넣으면, 경유 페이지(nswvault)의 숨겨진 직링크를 자동 파싱하고 최적 호스트(Send.now)의 CDN 고속 직링크를 획득하여 순차적으로 다운로드하도록 지원.
- **핵심 패턴**:
  1. **네이티브 C++ 텍스트 파서 (`LinkExtractor::ParseRawText`)**:
     - 마크다운 링크 `[Part.X](URL) (Size)` 및 평문 URL 정규식 추출
     - 호스트 블록 구분자(`Send:`, `1Fichier:`, `Megaup:`) 위치를 자동 분석하여 각 링크에 호스트 태그 자동 매핑
  2. **경유 페이지 및 호스트 직링크 자동 해석 (`LinkExtractor::ResolveLink`)**:
     - `nswvault.com/.../download/X` 접속 시 7초 카운트다운을 스킵하고 HTML 소스 내 `<a id="dl-link" href="...">`를 즉시 추출
     - `send.now` (Sendcm) 호스트 감지 시 `op=download2` 폼을 백그라운드 자동 POST하여 `302 Found` `Location` 헤더로부터 6.0 GB 초고속 CDN 직링크(`https://d8815.datatransfer.to/...`) 획득
  3. **순차 다운로드 의존성 큐잉 (`m_dependsOnId`)**:
     - 대용량 분할 파일들을 동시 다운로드할 경우 호스트의 IP당 동시접속 제한(IP Throttling)에 걸리는 문제를 방지하기 위해, Part 1만 기동하고 Part 2~5는 이전 파트에 대한 의존성 ID(`SetDependsOnId(prevId)`)를 부여하여 대기열(`Queued`)에 등록.
     - `DownloadManager::CheckQueue()`에서 이전 파트가 `Completed` 상태가 되는 즉시 다음 파트를 자동으로 연속 기동하여 사용자 개입 없이 전 파트가 순차 다운로드 완료되도록 보장.
  4. **웹 브라우저 복사 시 텍스트 전락 방지 및 스마트 클립보드 HTML(`HTML Format`) 자동 변환 원칙**:
     - **실제 문제/실수**: 사용자가 웹페이지에서 하이퍼링크가 걸린 텍스트(예: `Send: Part.1 (6 GB)...`)를 마우스로 드래그 복사(`Ctrl+C`)할 때, 기본 클립보드 일반 텍스트(`CF_UNICODETEXT`)에는 `href` 주소가 모두 탈락되고 보여지는 텍스트만 남음. 이를 기본 Win32 `EDIT` 컨트롤에 `Ctrl+V`로 붙여넣으면 링크 URL이 완전히 증발하여 링크 추출기가 아무런 링크도 찾지 못하는 치명적 맹점 발생.
     - **방지 원칙**:
       1. 클립보드의 `RegisterClipboardFormatW(L"HTML Format")`을 적극 조회하여 브라우저가 생성한 HTML 프래그먼트를 캡처할 것.
       2. `<a href="URL">라벨</a>` 태그를 `[라벨](URL)` 마크다운 형식으로 자동 변환하고 HTML 특수문자(`&nbsp;`, `&amp;` 등)를 디코딩하여 실제 다운로드 URL을 100% 복원할 것.
       3. 에디트 컨트롤을 서브클래싱하여 `WM_PASTE`(`Ctrl+V`) 시 자동으로 HTML 마크다운 변환 텍스트가 삽입되도록 하고, 원클릭 `📋 클립보드 붙여넣기` 버튼도 함께 제공하여 사용자 편의성을 극대화할 것.
       4. `LinkExtractor::ParseRawText`에서도 HTML 태그(`textToScan.find(L"<a ") != npos`)가 유입될 경우 자동 변환 후 정규식 파싱을 거치도록 다중 방어막을 구축할 것.

---

### 🛡️ 가짜 HTML 웹페이지 다운로드 차단 가드 (바이너리 확장자 + `text/html` 차단 원칙)
- **실제 실수 및 문제**:
  - MegaUp 랜딩 URL이나 중간 웹페이지를 다운로드 작업으로 넘겼을 때, 혹은 서버가 Cloudflare 차단 등으로 750.4KB짜리 HTML 웹페이지를 `200 OK`로 반환했을 때 발생함.
  - 프로그램이 `Content-Type: text/html`을 검사하지 않고 대상 파일명(`Fire_Emblem-...zip.002`, 원래 6 GB)에 750.4KB짜리 HTML 본문을 그대로 다운로드한 후 `TaskStatus::Completed`로 완료 처리해버림.
  - 사용자는 6 GB 파일이 정상 다운로드된 줄 알았으나 실제로는 열리지 않는 750KB짜리 가짜 HTML 파일을 보고 극도로 분노하게 됨.
- **방지 원칙**:
  1. `DownloadTask::WorkerLoop()`에서 `HttpEngine::QueryUrlInfo` 응답 헤더의 `Content-Type`을 필수 검사할 것.
  2. 만약 `Content-Type`에 `text/html`이 포함되어 있고 대상 파일 확장자가 바이너리/아카이브(`.zip`, `.rar`, `.7z`, `.001~.015`, `.nup`, `.iso`, `.exe`, `.bin`, `.mp4` 등)이거나 크기가 10MB 미만인 경우:
     - **절대로 디스크에 HTML 파일을 쓰거나 완료 처리하지 말고 즉시 다운로드를 차단**할 것.
     - 작업 상태를 `TaskStatus::Error`로 전환하고, 에러 메시지로 `L"웹페이지 또는 인간 확인(Cloudflare) 차단 페이지 감지 (더블클릭하여 브라우저에서 인증 필요)"`를 명확히 출력하여 사용자가 원인을 1초 만에 파악하도록 할 것.

---

### 🔄 동적 직링크 JIT(Just-In-Time) 갱신 및 만료(TTL) 방어 원칙
- **실제 문제**:
  - Send.now(datatransfer.to), 1Fichier(a-XX.1fichier.com) 등의 무료 파일 공유 사이트 직링크는 발급 후 1~4시간이 지나면 보안 토큰이 만료(TTL Expired)되어 `403 Forbidden` 또는 `404 Not Found` 에러를 반환함.
  - 사용자가 Part 1~5(각 6 GB, 총 30 GB)를 일괄 추출할 때 미리 5개의 직링크를 모두 뽑아두면, 1~2파트를 받는 수 시간 동안 3~5파트의 직링크가 만료되어 순차 큐에서 기동되는 순간 다운로드가 깨져버림.
- **방지 원칙**:
  1. 다운로드 작업(`DownloadTask`)은 중간 공유 사이트의 원본 URL(`m_originalUrl`)을 영속화하여 안전하게 보존할 것.
  2. 작업이 순차 큐에서 깨어나 실제 다운로드를 시작할 때(`WorkerLoop` 진입 시) 또는 첫 HTTP 연결에서 400+ 에러(403/404 등)가 발생하면, 캐시된 구 직링크 대신 **JIT(Just-In-Time) 방식으로 `LinkExtractor::ResolveLink()`를 동적으로 재호출하여 0초 전에 발급된 신선한 최신 직링크로 `m_url`을 교체**한 뒤 다운로드를 시작하도록 파이프라인을 구축할 것. 이를 통해 수십 기가의 대용량 파일을 몇 시간 동안 순차 다운로드하더라도 링크 만료가 원천 방어됨.

---

### 🤖 Cloudflare Turnstile 등 봇 인증 환경에서의 사용자 브라우저 인계(Handover) 및 크롬 확장 연동 원칙
- **철칙**:
  - 외부 데스크톱 앱이나 자동화 도구는 Cloudflare Turnstile, hCaptcha 등의 인간 확인 챌린지를 임의로 뚫거나 우회할 수 없으며 우회 시도를 해서도 안 됨.
- **우아한 인계(Handover) 파이프라인**:
  1. 링크 추출기(`LinkExtractor::ResolveMegaup`)에서 `download.megaup.net`과 같이 Turnstile 게이트가 존재하는 호스트를 감지하면 링크 상태를 `LinkStatus::NeedsHumanVerification`으로 지정하고 `⚠️ 인간 확인 필요 (더블클릭하여 브라우저 열기)`로 명확히 표시할 것.
  2. 일괄 추출 리스트뷰 및 메인 다운로드 리스트뷰에서 해당 항목을 더블클릭(`NM_DBLCLK`)하거나 우클릭 메뉴를 선택하면, 기본 브라우저(`ShellExecuteW`)로 해당 랜딩 페이지를 즉시 열어줄 것.
  3. 사용자가 브라우저에서 챌린지를 클릭하여 정당하게 통과하고 다운로드 버튼을 누르면, 백그라운드에 상주하는 EasyDownload 크롬 확장 프로그램이 브라우저 쿠키와 함께 해당 직링크를 자동 가로채서 EasyDownload 메인 창으로 즉시 전달(In-place Intercept)하여 6 GB 파일이 안전하게 다운로드되도록 완결할 것.
  4. **다운로드 중 Cloudflare 차단이 감지되면 브라우저를 자동으로 열고, 확장프로그램 쿠키로 실패 작업을 재사용할 것 (2026-12-01)**:
     - `DownloadTask`에서 바이너리 대신 HTML(차단 페이지)이 오면 `Cloudflare-BLOCKED`로 로그에 남기고 `ShellExecuteW`로 해당 URL을 기본 브라우저에 즉시 열 것 (사용자가 더블클릭할 때까지 기다리지 말 것). 사용자가 브라우저에서 인간 확인을 완료한 뒤 크롬 확장프로그램 버튼을 누르면, 확장프로그램이 직링+쿠키를 프로그램에 보내고, 프로그램은 같은 URL의 Cloudflare 실패 작업을 찾아 쿠키를 갱신해 그 작업을 재시도(`Resume()`)할 것 — 새 작업을 중복 생성하지 말 것 (`MainWindow::WM_EXT_DOWNLOAD`에서 `SetCookies()`로 갱신). 프로그램 혼자서는 Cloudflare Turnstile을 풀 수 없으므로, 사람(브라우저 인증) + 확장프로그램(쿠키 전달) 조합이 정식 경로임.

---

### 🛑 창 조작/마우스 클릭 시 프로그램 멈춤(Freezing) 및 타이머 중단 방지 원칙 (Zero-Freeze UI)
- **실제 실수 및 문제**:
  1. **마우스 클릭 시 모달 루프로 인한 타이머 멈춤**: 사용자가 창의 제목 표시줄(타이틀바), 창 테두리, 리스트뷰를 마우스 왼쪽 버튼으로 꾹 누르고 있으면 Windows `DefWindowProc` 내부의 마우스 추적 모달 루프가 실행됨. 이때 `WM_TIMER`는 메시지 큐의 최하위 우선순위이므로 메시지 디스패치가 지연되어 다운로드 속도와 화면 갱신이 마우스를 누르고 있는 동안 완전히 멈춘 것처럼 얼어붙음.
  2. **`AttachThreadInput`으로 인한 UI 스레드 영구 프리징(응답 없음)**: 외부 프로세스(크롬 등)로부터 창을 화면 맨 앞으로 띄우기 위해 `AttachThreadInput`을 사용했으나, 상대 스레드가 비정상 상태이거나 동기화 경합 시 호출 스레드(우리 UI 스레드)까지 함께 데드락(Deadlock)에 걸려 창을 클릭하는 순간 프로그램 전체가 '응답 없음'으로 뻗어버림.
  3. **리스트뷰 클릭 시 이벤트 폭주**: 항목 클릭 시 `LVN_ITEMCHANGED`가 무차별 발생하여 무거운 세그먼트바 재계산이 연쇄 실행되면서 마우스 반응이 둔화됨.
- **방지 원칙 (Zero-Freeze & Smooth UX 파이프라인)**:
  1. **타이머 콜백 프로시저(`TIMERPROC`) 직접 연결**:
     - `SetTimer(m_hWnd, ID_TIMER_UPDATE, 250, UpdateTimerProc);`와 같이 정적 타이머 콜백(`TIMERPROC`)을 필수로 지정할 것.
     - `TIMERPROC`이 지정되면 `DispatchMessage`가 윈도우 프로시저를 거치지 않고 타이머 콜백을 다이렉트로 즉시 실행하므로, 사용자가 창 타이틀바를 꾹 누르고 있거나 창을 드래그하는 중에도 실시간 속도 갱신이 0.1초의 멈춤 없이 100% 매끄럽게 작동함.
  2. **창 이동/크기 조절 중 무거운 UI 갱신 일시 스킵 (`WM_ENTERSIZEMOVE` / `WM_EXITSIZEMOVE`)**:
     - `m_isDraggingOrSizing` 불리언 가드를 두고 창을 드래그하거나 리사이징하는 동안에는 리스트뷰 전체 텍스트 재작성을 생략하고 상태표시줄만 갱신하여 마우스 드래그 시 덜컹거림(Jitter)과 깜빡임을 원천 차단할 것.
  3. **`AttachThreadInput` 영구 퇴출**:
     - 데드락의 원흉인 `AttachThreadInput`을 코드베이스에서 영구히 삭제할 것.
     - `AllowSetForegroundWindow(ASFW_ANY)` + `SetWindowPos(HWND_TOPMOST -> HWND_NOTOPMOST)` + `BringWindowToTop` + `SetForegroundWindow`의 안전한 비차단 표준 조합만 사용하여 0ms 안전 활성화를 보장할 것.
  4. **`LVN_ITEMCHANGED` 실제 선택 변경 필터링**:
     - `(pnmv->uChanged & LVIF_STATE) && (pnmv->uNewState & LVIS_SELECTED)`일 때만 반응하도록 엄격히 가드를 쳐 불필요한 이벤트 폭주를 방어할 것.

---

### ⚡ 1회성 토큰 CDN(MegaUp, 1Fichier) 및 단일 연결 호스트의 사전 탐색(Probe) 소진 방지 및 Zero-Probe 직결 스트리밍 원칙
- **실제 실수 및 문제**:
  1. **사전 Probe(`Range: bytes=0-0`)로 인한 1회성 토큰 즉시 소진(Burnout)**:
     - MegaUp, 1Fichier(무료 티어) 등 엄격한 파일 호스팅 사이트는 직링크 발급 시 '1회용 다운로드 토큰' 또는 '동시 접속 1개 제한' 정책을 가짐.
     - 다운로더가 실제 전송 전 파일 크기와 Range 지원 여부를 확인하기 위해 관례적으로 보낸 사전 탐색 요청(`QueryUrlInfo` 내 `Range: bytes=0-0`)을 서버가 첫 다운로드로 인식하여 토큰을 즉시 소각하거나 연결을 닫아버림.
     - 탐색 소켓이 닫힌 뒤 실제 다운로드를 위해 `DownloadRange`로 재연결하는 순간 서버는 이미 소진된 토큰으로 판정하여 `403 Forbidden`, `410 Gone`, `416 Range Not Satisfiable` 또는 `15분 쿨다운(Wait 15 minutes)`을 반환하여 다운로드가 0%에서 실패함.
  2. **크롬 브라우저 User-Agent 불일치로 인한 Cloudflare 403 차단**:
     - 크롬 확장에서 Cloudflare Turnstile을 통과한 뒤 직링크를 넘겨주었으나, C++ 다운로더가 크롬의 실제 `User-Agent`를 상속받지 않고 하드코딩된 구버전 User-Agent(`Chrome/130...`)로 요청하여 Cloudflare 핑거프린트 불일치로 즉시 403 차단됨.
  3. **이미 완성된 직링크를 `LinkExtractor`로 재추출하여 파괴**:
     - 크롬 확장에서 이미 정상 파싱/인계된 최종 CDN 직링크(`download.megaup.net`, `a-XX.1fichier.com`)를 작업 루프(`WorkerLoop`)에서 중간 공유 URL로 오인하여 `LinkExtractor::ResolveLink`를 다시 실행해버려, 쿠키도 없는 상태에서 오류 HTML 페이지로 직링크를 덮어써버림.
- **방지 원칙 (Zero-Probe Direct Streaming 파이프라인)**:
  1. **사전 Probe 완전 배제 (단 1번의 직결로 헤더 확인 및 데이터 스트리밍 동시 완결)**:
     - `IsSingleConnectionHost` 또는 분할 수 1개인 작업에 대해서는 사전 탐색 요청(`QueryUrlInfo`)을 일절 보내지 말 것.
     - 곧바로 `DownloadDirectStream`을 호출하여 단 1개의 HTTP GET 연결을 수립하고, 응답 헤더(`200 OK` 또는 `206 Partial Content`) 수신 즉시 인라인 콜백(`onHeadersReceived`)에서 `Content-Length`, `Content-Disposition`, `Content-Type`을 검증한 뒤 해당 소켓을 끊지 않고 그대로 본체 파일 데이터 스트리밍(`WinHttpReadData` -> `WriteFile`)으로 직결 완결할 것.
  2. **브라우저 User-Agent 및 세션 쿠키 100% 무결 상속**:
     - 크롬 확장 프로그램(`background.js`)에서 인계 시 `navigator.userAgent`를 페이로드에 필수 동봉하고, `LocalServer` -> `DownloadRequest` -> `DownloadManager::AddTask` -> `DownloadTask` -> `HttpEngine`으로 온전히 전달하여 WinHTTP 세션 생성(`WinHttpOpen`) 시 해당 User-Agent를 정확하게 적용할 것.
  3. **직링크 보호 가드 (Already-Direct Guard)**:
     - 이미 `userAgent`와 `cookies`가 구비되어 인계되었거나, 도메인/경로에 CDN 직링크 특성(`download.megaup.net`, `1fichier.com/c`, `a-XX.1fichier.com`)이 있는 경우 `LinkExtractor::ResolveLink`의 재추출 대상에서 무조건 제외하여 유효한 직링크가 파괴되는 결함을 원천 방지할 것.
  4. **링크 추출기(`LinkExtractor::Resolve1Fichier`) 내 직링크 대상 사전 탐색(`QueryUrlInfo`) 절대 금지 및 쿨다운 감지**:
     - `DownloadTask` 본체에서는 `IsSingleConnectionHost`를 통해 사전 Probe를 우회하도록 잘 방어했으나, 정작 링크를 최초 발급하는 `LinkExtractor::Resolve1Fichier` 내부에서 직링크를 얻은 후 헤더 정보를 채운답시고 `HttpEngine::QueryUrlInfo(outDirectUrl)`를 호출함.
     - 이로 인해 1회성 토큰(`a-XX.1fichier.com/cXXXXX`)이 다운로드 시작 직전에 1바이트 Range 요청으로 즉시 소진되어, 본체 다운로드 엔진이 접속했을 때는 **HTTP 410 Gone (`Expired/invalid token`)**이 반환되고 236분 IP 쿨다운이 걸리는 치명적 결함 발생.
     - **방지 원칙**: 링크 추출기 내에서도 발급받은 직링크에 대해서는 절대로 `QueryUrlInfo`를 호출하지 말 것. 파일명과 용량은 랜딩 페이지 HTML(`<span class="tier-name">`, `<span class="tier-feat">`)에서 정규식으로 안전하게 파싱하고, 직링크는 온전한 미사용 상태 그대로 본체 `DownloadDirectStream`으로 넘길 것. 또한 1fichier 무료 쿨다운(대기 시간) 감지 시 무의미한 에러 대신 정확한 대기 분(`N분 대기 필요`)을 사용자에게 통지할 것.

  5. **직링 자체가 입력으로 들어온 경우 `Resolve1Fichier` 조기 반환 (2026-12-01, v1.6.5)**:
     - **실제 실수**: 사용자가 파일 페이지가 아니라 이미 발급된 직링(`a-XX.1fichier.com/c...`)을 그대로 붙여넣으면, `Resolve1Fichier`가 이를 파일 페이지로 오인해 첫 단계에서 `DownloadBuffer` GET으로 조회해버려 1회용 토큰이 그 자리에서 탔다. 이후 본체 다운로드 GET은 410 Gone으로 실패했다. 크롬은 한 번만 GET해서 되는데 프로그램만 두 번 접속한 셈이었다.
     - **방지 원칙**: `Resolve1Fichier` 진입 즉시 입력 URL이 직링(`1fichier.com/c` 포함)이면 GET/POST를 일절 하지 않고 직링을 그대로 `outDirectUrl`로 반환할 것. 파일명/크기는 다운로드 때 응답 헤더(`Content-Disposition`/`Content-Length`)에서 가져온다. 또한 직링 다운로드 시 Referer가 비어 있으면 `https://1fichier.com/`을 기본 Referer로 보내, Referer 없이 GET해 차단/HTML 오류 페이지가 와서 토큰이 타는 것을 막을 것.

  6. **진단 로그는 요청 URL만 찍지 말고 원인(상태 코드·Cloudflare 감지·Resolve 결과)까지 찍을 것 (2026-12-01)**:
     - **실제 실수**: 1fichier 410 진단용 로그가 `DownloadDirectStream/QueryUrlInfo/DownloadBuffer` 진입 시 URL만 기록하고 실제 HTTP 상태 코드와 응답 내용을 안 찍었다. 그래서 파일 페이지 다운로드가 실패했을 때 로그만 보고는 원인을 못 찾았다 — 프로그램이 이미 `Cloudflare 차단 페이지 감지`라고 에러 메시지에 써뒀는데도 로그에는 안 보여서 헤맸다.
     - **방지 규칙**: 진단 로그는 원인을 찍을 것. (a) `QueryUrlInfo/DownloadDirectStream/DownloadBuffer`는 응답을 받은 뒤 실제 HTTP 상태 코드를 로그에 남길 것 (진입 시 status=0만 찍지 말 것). (b) `Resolve1Fichier`는 직링 발견/대기(WAIT)/실패(직링 없음) 결과를 로그에 남길 것. (c) 파일 페이지 HTML에 Cloudflare 마커(`Cloudflare`, `cf-challenge`, `turnstile`)가 있으면 `CLOUDFLARE-BLOCKED`로 로그에 남길 것. (d) `DownloadTask`에서 Cloudflare 차단 페이지를 감지하면 `Cloudflare-BLOCKED`로 로그에 남길 것. 로그는 사용자가 직접 유지하라고 한 기능이므로, 다음 릴리즈에도 유지할 것 (임시 테스트용으로 빼지 말 것).

---

### 📦 바이너리/설치 파일 다운로드 시 Content-Encoding 압축 해제 비활성화(autoDecomp = 0) 및 `Accept-Encoding: identity` 강제 원칙
- **실제 실수 및 치명적 버그**:
  - Google CDN(`edgedl.me.gvt1.com`) 등 최신 CDN 서버에서 Antigravity IDE 설치 파일(`Antigravity IDE.exe`)을 다운로드할 때, 클라이언트가 `Accept-Encoding: gzip`을 지원한다고 알리면 서버는 gzip으로 압축된 스트림(199,194,160 바이트)을 전송하고 `Content-Encoding: gzip`, `x-identity-content-length: 199649432`를 응답함.
  - `HttpEngine.cpp`에서 `QueryUrlInfo` 요청 시 `autoDecomp = WINHTTP_DECOMPRESSION_FLAG_GZIP | WINHTTP_DECOMPRESSION_FLAG_DEFLATE`가 켜져 있어 WinHttp가 자동으로 `Accept-Encoding: gzip`을 헤더에 삽입했고, 헤더 조회의 `Content-Length`가 압축 크기인 199,194,160 바이트로 잘못 등록됨.
  - 하지만 실제 멀티파트 분할 다운로드(`DownloadRange`) 루프에서는 압축 해제 없이 원본 무압축 바이트 스트림을 그대로 수신하여 타겟 파일에 기록함. 이로 인해 원본 크기인 199,649,432 바이트 중 잘못 등록된 199,194,160 바이트까지만 받고 다운로드를 종료하여, **파일 끝단의 455,272 바이트(455 KB, 디지털 서명 Authenticode 및 무결성 트레일러 영역)가 잘려나간 채 저장**됨.
  - 사용자가 이 파일을 실행하자 Windows 설치 마법사가 `"setup file are corrupt"` 오류 창을 띄우며 설치가 완전히 실패함.
- **방지 원칙 (Binary Integrity & Identity Encoding 파이프라인)**:
  1. **WinHttp 자동 압축 해제 영구 비활성화 (`autoDecomp = 0`)**:
     - `QueryUrlInfo`, `DownloadRange`, `DownloadDirectStream` 등 다운로더의 모든 HTTP 요청 핸들에 대해 `DWORD autoDecomp = 0; WinHttpSetOption(hRequest, WINHTTP_OPTION_DECOMPRESSION, &autoDecomp, sizeof(autoDecomp));`를 필수로 적용할 것.
  2. **`Accept-Encoding: identity` 명시적 강제**:
     - CDN 및 프록시가 임의로 바이너리 파일을 gzip/deflate/br 등으로 압축하거나 전송 인코딩을 변형하지 못하도록, 요청 헤더에 반드시 `Accept-Encoding: identity\r\n`을 최우선 명시할 것.
  3. **헤더 크기와 스트림 크기의 100% 일치 보장**:
     - 다운로드 가속기는 원본 파일의 순수 1:1 바이너리 바이트 스트림을 조각별로 나누어 쓰는 구조이므로, 헤더에서 보고된 `Content-Length`와 디스크에 기록되는 바이트 오프셋이 단 1바이트의 오차도 없이 완벽하게 일치해야 함. 압축 인코딩을 원천 배제함으로써 디지털 서명 잘림 및 설치 파일 손상(`corrupt`)을 100% 영구 방지할 것.

---

### 💾 미완성 다운로드(`*.egpart`) 메타데이터 V2 영속화 및 이어받기 복구(Resume & Import) 원칙
- **배경 및 원리**:
  - 다운로드 도중 예기치 않은 종료나 작업 목록 삭제 등으로 큐에서 기록이 사라졌더라도, 디스크에 미완성 파일과 `*.egpart` 청크 정보 파일이 남아 있다면 이미 다운로드된 바이트를 보존하고 나머지 빈 부분만 이어서 받아야 함.
  - 기존에는 `.egpart`에 출처 URL이 기록되지 않았고, 새 다운로드 추가 시 `GenerateUniqueSavePath`가 디스크에 파일이 존재함을 감지하고 `(1)`을 붙여 새 파일로 분리해 버려 기존 `.egpart`와 연결되지 못함.
- **방지 원칙 및 V2 복구 파이프라인**:
  1. **`.egpart` 메타데이터 V2 영속화**:
     - `SaveResumeState` 시 `EGPART_V2` 매직 넘버와 함께 `URL`, `ORIG_URL`, `REFERER`, `USER_AGENT`, `TOTAL_BYTES`를 함께 기록할 것.
     - 구버전 `.egpart`(숫자 시작 포맷)도 정상 파싱할 수 있도록 하위 호환성을 100% 보장할 것.
  2. **미완성 다운로드 복구(`ImportEgpartFile`) 메뉴 제공**:
     - 메인 메뉴 `[파일] -> [미완성 다운로드 복구 (.egpart)...]`를 통해 사용자가 디스크의 `.egpart`를 선택하면, 메타데이터를 파싱하여 작업 목록으로 즉시 복구(Paused)하고 이전 지점부터 이어받기를 진행할 수 있도록 할 것.
  3. **동일 파일명 새 다운로드 시 `(1)` 중복 생성 방지**:
     - `GenerateUniqueSavePath`에서 대상 파일이 디스크에 존재하더라도 `*.egpart`가 함께 존재하고 현재 다른 작업이 사용 중이지 않다면 `(1)`을 붙이지 않고 기존 경로를 반환하여 기존 미완성 파일에 자동 연결되도록 할 것.
  4. **1회성 토큰 호스트(1fichier 등)의 Range 사전 Probe 금지 철칙 유지**:
     - 1fichier 등 무료 티어에서 Range 이어받기를 지원하지 않는 호스트는 절대로 `Range: bytes=N-`나 사전 Probe를 보내지 말고 `startByte = 0`으로 안전하게 단일 연결 직결 스트리밍할 것.

---

### 🛑 브라우저 확장 가로채기 시 비-GET(POST 폼 제출, 2FA 복구 코드 등) 및 세션 민감 파일 자동 바이패스 원칙
- **실제 문제/실수**:
  - GitHub 2단계 인증(2FA) 설정 과정에서 사용자가 복구 코드(`github-recovery-codes.txt`) 다운로드 버튼을 클릭했을 때, 크롬 확장 프로그램이 HTTP 메서드를 확인하지 않고 무조건 `chrome.downloads.cancel`로 크롬 다운로드를 취소한 후 EasyDownload로 URL을 전달함.
  - 하지만 GitHub 복구 코드 다운로드는 단순 URL이 아니라 CSRF 토큰(`authenticity_token`)이 포함된 **`<form method="post">` 폼 제출** 방식이었음.
  - 외부 데스크톱 앱(WinHttp)은 GET 방식으로 해당 URL에 접근하므로 GitHub 서버가 **`HTTP 404 Not Found`**(또는 422 Unprocessable Entity)를 응답하여 다운로드가 실패하고, 크롬의 원본 다운로드도 삭제되어 복구 코드를 분실하는 치명적 문제 발생.
- **방지 원칙**:
  1. **비-GET(POST 등) 요청 가로채기 절대 금지**:
     - `item.method && item.method.toUpperCase() !== "GET"`인 경우, 외부 가속기가 브라우저의 폼 데이터(Payload)나 CSRF 토큰을 재현할 수 없으므로 무조건 가로채기를 중단하고 **크롬 브라우저가 원본대로 직접 네이티브 다운로드**하도록 즉시 반환(Bypass)할 것.
  2. **계정/보안 세션 민감 경로 사전 필터링**:
     - `/two_factor_authentication/`, `/recovery_download`, `/password_reset`, `/sessions`, `/login` 등 브라우저 내부 세션 전용 경로는 URL 단계에서 즉시 바이패스할 것.
  3. **비-Range 단일 스트림 및 동적 스트리밍(`contentLength <= 0`) 완료 보장**:
     - GitHub 코드 저장소 ZIP 다운로드(`archive/refs/heads/main.zip` -> `codeload.github.com`)처럼 Range를 지원하지 않고 청크 전송(`Content-Length: -1`)되는 스트림의 경우, `m_chunkDynamicEnds[0]`을 명시적으로 초기화하고 EOF(`bytesRead == 0`) 도달 시 수신 바이트 크기로 `m_totalBytes`를 최종 확정하여 100% 정상 완료를 보장할 것.

---

### 🎛️ 크롬 확장 프로그램 일반 파일 가속과 동영상 플로팅 다운로드 버튼의 독립적 제어(Option A) 원칙
- **실제 문제/실수**:
  - 확장 프로그램 팝업에 `[x] 브라우저 다운로드 자동 가속` 스위치 1개만 배치되어 있어, 사용자가 일반 파일 다운로드 가속을 끄더라도 웹페이지 동영상 플레이어 상단에 나타나는 파란색 [EasyDownload] 플로팅 버튼은 여전히 보이고 클릭 시 다운로드까지 진행됨.
  - 사용자는 "스위치를 껐는데 왜 동영상 다운로드 버튼이 계속 보이고 동작하느냐"며 혼란을 겪음.
- **방지 원칙**:
  1. **독립된 2대 핵심 기능의 UI 분리 (Option A 표준)**:
     - 팝업 하단에 스위치를 명확히 2개로 분리 제공:
       1) `[x] 브라우저 파일 다운로드 가속` (`interceptDownloads`): 일반 파일(ZIP, EXE 등) 가로채기 ON/OFF
       2) `[x] 동영상 다운로드 플로팅 버튼 표시` (`showVideoButtons`): 웹 비디오 플레이어 상단 버튼 ON/OFF
  2. **DOM 인라인 버튼 실시간 갱신 및 완전 숨김**:
     - `chrome.storage.onChanged`를 `content.js`에 연동하여, 사용자가 팝업에서 스위치를 끄는 순간 페이지 새로고침 없이도 현재 열려 있는 탭의 모든 비디오 플로팅 버튼이 `display: none`으로 즉시 사라지도록 구성할 것.

---

### 🎬 YouTube 채널 멤버십 및 연령 제한 동영상 다운로드를 위한 Netscape 쿠키 연동 및 오류 상세 안내 원칙
- **실제 문제/실수**:
  - 사용자가 YouTube 채널 멤버십에 가입되어 브라우저에서는 영상을 정상 시청할 수 있음에도, EasyDownload로 다운로드하면 `상태: 오류 (YouTube 다운로드 실패 (yt-dlp 실행 오류 또는 차단))`로 실패함.
  - 원인:
    1. 데스크톱 앱의 `DownloadTask` 및 `HlsDownloader`가 `yt-dlp`를 호출할 때 쿠키(`m_cookies`)를 전혀 전달하지 않아 비로그인(게스트) 세션으로 실행됨.
    2. yt-dlp의 `--cookies-from-browser chrome` 옵션은 Windows 환경에서 Chrome이 실행 중일 때 브라우저의 SQLite 쿠키 DB 잠금(`LOCKED`) 및 신규 DPAPI 암호화(App-Bound Encryption)로 인해 실패함.
    3. 반면 EasyDownload 크롬 확장 프로그램은 브라우저 내부에서 복호화된 쿠키(`chrome.cookies`)에 직접 접근할 수 있음에도, 단순 `name=value;` 문자열로만 넘기거나 YouTube 인증 도메인(`.youtube.com`, `.google.com`) 쿠키를 온전히 추출하지 않음.
    4. 또한 `yt-dlp`가 출력한 구체적인 에러 메시지(예: `Join this channel to get access to members-only content`)를 캡처하지 않고 막연한 일반 오류 메시지만 표시하여 사용자가 원인을 알 수 없었음.
- **방지 원칙 (Netscape Cookie Seamless Bridge & Error Surfacing)**:
  1. **크롬 확장 프로그램의 표준 Netscape HTTP 쿠키 파일 포맷 변환 (`getYouTubeNetscapeCookies`)**:
     - YouTube 다운로드 시 `youtube.com` 및 `google.com` 도메인의 모든 활성 세션 쿠키를 조회하여, yt-dlp 표준 규격인 7개 탭 구분자(`domain \t flag \t path \t secure \t expiration \t name \t value`)의 Netscape 쿠키 포맷 문자열로 변환하여 데스크톱 앱으로 전송할 것.
  2. **안전한 임시 쿠키 파일 생성 및 RAII 자동 삭제 (`CreateTempCookieFile` + `TempCookieFileCleanup`)**:
     - C++ 코어는 수신한 쿠키 문자열을 `%TEMP%\easydl_yt_cookies_<GUID>.txt` 임시 파일로 UTF-8 기록하고, `yt-dlp` 명령줄에 `--cookies "<파일경로>"`를 추가하여 실행할 것.
     - 작업 완료(성공 또는 에러) 즉시 RAII 소멸자를 통해 디스크 상의 임시 쿠키 파일을 100% 안전하게 삭제(`DeleteFileW`)하여 사용자 개인정보 및 세션 토큰 유출을 원천 방지할 것.
  3. **yt-dlp 에러 메시지 정밀 캡처 및 친절한 안내 (`pOutError`)**:
     - `ERROR:` 라인을 실시간 파싱하여 `Join this channel` / `members-only` 감지 시 `"채널 멤버십 전용 동영상입니다. Chrome에서 해당 채널 회원으로 가입된 계정으로 로그인한 상태에서 다운로드해 주세요."`, 연령 제한 감지 시 `"연령 제한 동영상입니다. Chrome에서 성인 인증된 Google 계정으로 로그인한 상태에서 다운로드해 주세요."` 등 명확한 해결 가이드를 UI에 표시할 것.

---

### ⚠️ DownloadManager::AddTask 비동기 스레드 즉시 기동 시 메타데이터(`isAudioOnly`, `audioFormat`) 경합 상태(Race Condition) 방지 원칙
- **실제 실수**:
  - `isAudioOnly`와 `audioFormat` 프로퍼티를 추가할 때, `task = m_downloadManager->AddTask(url, savePath, ..., true);`로 작업을 등록한 뒤 반환받은 포인터로 `task->SetIsAudioOnly(isAudioOnly);`를 호출함.
  - 하지만 `AddTask` 내부에서 `startImmediately = true`가 전달되면 워커 스레드(`WorkerLoop`)가 즉시 분기되어 비동기로 실행됨.
  - 이로 인해 워커 스레드가 다른 CPU 코어에서 먼저 돌아 `HlsDownloader::DownloadWithYtDlp`로 진입한 뒤에야 메인 스레드의 `SetIsAudioOnly(true)`가 호출되는 심각한 **경합 상태(Race Condition)**가 발생함.
  - 결과적으로 사용자가 YouTube에서 '🎵 MP3 오디오'를 선택했음에도 불구하고, 초기 플래그 미반영으로 인해 `.mp4` 대용량 동영상 스트림으로 다운로드되는 치명적 버그 유발.
- **방지 원칙**:
  1. `DownloadManager::AddTask` 시그니처 자체에 `bool isAudioOnly = false, const std::wstring& audioFormat = L"mp3"`를 기본 매개변수로 명시적으로 추가할 것.
  2. 작업 객체(`DownloadTask`)를 생성한 직후이자 `task->Start()`를 호출하기 **이전(동기 구간)**에 모든 스트림 모드 메타데이터를 100% 주입 완료할 것.
  3. 작업 스레드가 기동된 이후 외부에서 핵심 동작 모드 플래그를 사후 설정하는 비동기 레이스 패턴을 프로젝트 전반에서 원천 차단할 것.

---

### 🎵 웹페이지 순수 `<audio>` 태그/스트림 감지(Sniffing) 시 최소 높이(Min-Height) 가드 차단 방지 및 오디오 전용(MP3/M4A) 추출 파이프라인
- **실제 문제/실수**:
  1. 웹페이지 미디어 다운로드 감지 로직(`content.js`)에서 비디오 태그의 오탐지(보이지 않는 광고, 1px 트래커 등)를 막기 위해 `rect.height < 90 || rect.width < 120` 필터 가드를 사용하고 있었음. 그러나 순수 웹 오디오 플레이어(`<audio controls>`)는 기본 브라우저 렌더링 높이가 30px ~ 54px에 불과하여 이 검사 조건에 걸려 다운로드 오버레이 버튼이 전혀 표시되지 않는 치명적인 탐지 누락이 발생함.
  2. 또한 영상 플랫폼(YouTube 등)이나 웹페이지에서 오디오만 필요한 경우임에도 불구하고 전체 1080p/4K 대용량 영상 스트림(수백 MB)을 전부 다운로드한 후 후처리하려 하면 사용자 대역폭과 시간이 극심하게 낭비됨.
- **방지 원칙**:
  1. **DOM 스니핑 시 `<audio>` 태그 높이 가드 완화**:
     - 타겟 엘리먼트가 오디오인지 여부(`isAudio = el.tagName.toLowerCase() === "audio"`)를 식별하여, 오디오 태그의 경우 최소 높이 제한을 `24px`로 완화(`minH = isAudio ? 24 : 90`)하고 전용 오디오 뱃지(클래스 `audio`) 및 음표(🎵) 아이콘을 적용할 것.
  2. **Chrome 확장 백그라운드 오디오 MIME/확장자 자동 스니핑**:
     - `webRequest.onHeadersReceived`에서 `audio/*` MIME 타입 및 `.mp3`, `.m4a`, `.aac`, `.flac`, `.wav`, `.ogg`, `.opus` 확장자를 자동 인터셉트하여 오디오 전용 스트림으로 분류 및 브리지 전달할 것.
  3. **YouTube 오디오 직접 추출 및 대역폭 95% 절감 파이프라인**:
     - YouTube 영상에서 오디오 다운로드 선택 시(MP3 320kbps 초고음질 또는 M4A 원본 무손실/고속), 비디오를 일절 받지 않고 `yt-dlp`의 `-x --audio-format mp3 --audio-quality 0` 및 `-f "ba[ext=m4a]/ba/best" -x --audio-format m4a` 옵션을 통해 순수 오디오 트랙(수 MB)만 직접 타겟팅하여 다운로드함으로써 대역폭 95% 이상 절감 및 수초 내 다운로드를 완결할 것.

---

### ⚠️ 크롬 확장 자바스크립트 코드 수정 시 `node -c` 구문(Syntax) 무결성 사전 검증 필수화
- **실제 실수**:
  - `extension/content.js`에 YouTube 오디오 다운로드 옵션을 추가하는 과정에서, 함수 종료 블록에 닫는 중괄호(`}`)가 중복 포함되어 `SyntaxError: Unexpected token 'function'` 구문 에러가 발생함.
  - C++ 코드는 MSBuild가 컴파일 타임에 즉시 문법 에러를 잡아주지만, 자바스크립트 코드는 런타임 인터프리터 언어이므로 사전 구문 검증 없이 배포하면 Chrome이 해당 스크립트 파싱을 거부하고 실행을 통째로 중단함.
  - 이로 인해 팝업 창(`popup.js`)에는 정상 노출되면서도 웹페이지 화면(`content.js`)에서는 다운로드 오버레이 버튼이 전혀 나타나지 않는 치명적인 UI 먹통 버그를 유발함.
- **방지 원칙**:
  1. `extension/` 디렉터리의 자바스크립트(`content.js`, `background.js`, `popup.js` 등)를 한 줄이라도 수정했을 때는 무조건 배포 전 `node -c <파일명>` 명령어로 구문(Syntax) 유효성을 사전 검사하여 구문 오류(code 0) 여부를 100% 확인할 것.
  2. 스크립트 수정 완료 후에는 빌드 산출물 폴더(`bin/Release/extension/`)로의 동기화 복사를 자동 완결하여 인스톨러 및 포터블 패키지에 구버전이나 결함 코드가 남지 않도록 보장할 것.




---

### 1fichier 파일 페이지 붙여넣기 시 파일명이 download.bin으로 저장되는 문제 (2026-12-02, v1.6.6)
- **실제 문제/실수**:
  1. 사용자가 파일 페이지 URL(`1fichier.com/?...`)을 붙여넣는데도 파일이 `download.bin`으로 저장됨. 처음엔 직링(`a-XX.1fichier.com/c...`)을 붙여넣은 줄 알고 잘못 짚음 — **사용자 말(파일 페이지 붙여넣기)을 먼저 믿고 로그로 확인할 것**.
  2. 로그 확인 결과: 18:44에 파일 페이지 GET status=200, DIRECT-LINK-FOUND까지 성공했는데 파일명만 download.bin. 즉 페이지 fetch는 되는데 파일명 추출이 실패한 것.
  3. 원인: 파일명 추출이 `<span class="tier-name">` 정규식 하나에만 의존하는데, 현재 1fichier 페이지 HTML에는 tier-name이 더 이상 매칭되지 않음. 추출 실패 시 outFilename이 빈 채로 남고, 다운로드 시 Content-Disposition도 없으면 download.bin으로 굳어짐.
  4. 부수 실수: 버전 올릴 때 PowerShell `Get-Content | Set-Content -NoNewline`으로 .rc를 다시 써서 한글 문자열이 깨지고 RC2104 빌드 에러 발생. **.rc 같은 인코딩 민감 파일은 PowerShell 텍스트 파이프로 다시 쓰지 말 것. 바이트 단위 Python replace로 ASCII 부분만 교체할 것.**
- **수정 (v1.6.6)**:
  1. `LinkExtractor::Resolve1Fichier`에 `<title>` 폴백 추가: tier-name이 비어있으면 `<title>파일명 - 1fichier.com</title>`에서 파일명 추출 (일반 홈페이지 타이틀 "Cloud Storage"는 제외). 추출 결과를 `DebugLogLink("Resolve1Fichier FILENAME" / "FILENAME-EMPTY")`로 로그에 남겨 원인 확인 가능하게 함.
  2. `HttpEngine::DownloadDirectStream`의 Content-Disposition 읽기를 512자 고정 버퍼 → two-pass 동적 할당으로 교체 (긴 파일명이 잘리던 문제).
- **방지 원칙**:
  1. 외부 사이트(1fichier 등) HTML 파싱은 단일 패턴에 의존하지 말고 폴백을 둘 것. 페이지 구조는 예고 없이 바뀜.
  2. 파일명 추출 실패 시 로그에 원인을 남길 것 (추출 성공/실패를 DebugLog로 기록).
  3. .rc 파일 버전 변경은 바이트 단위 교체로 할 것 (PowerShell Set-Content 금지).


---

### 1fichier 무료 다운로드 대기 타이머 미대기로 직링 생성 실패 (2026-12-02, v1.6.7)
- **실제 문제/실수**:
  1. v1.6.6 테스트에서 새 파일(`007 - RACING.pkg`) 다운로드 실패. 로그: 파일명은 제대로 추출됨 (`FILENAME url=007 - RACING.pkg` — tier-name 동작) 그러나 `FAILED-no-direct-link` 후 `Cloudflare-BLOCKED`.
  2. 원인: 1fichier 무료 다운로드는 페이지에 `var ct = 60;` 카운트다운이 있고, 60초가 지나야 "Free download" 버튼이 활성화됨. 프로그램이 GET 직후 바로 POST해서 직링이 안 나옴. 브라우저는 사람이 60초를 기다리니까 되던 것.
  3. 부수: 브라우저 자동 열기(`ShellExecuteW`)가 조용히 실패해도 로그에 안 남음 — 반환값을 검사 안 했음.
- **수정 (v1.6.7)**:
  1. `LinkExtractor::Resolve1Fichier`에서 POST 전에 `var ct = N;`을 읽어 N초 대기 (abort 가능, 최대 300초, `WAIT-TIMER` 로그). 대기 후 POST하면 직링이 나옴.
  2. `DownloadTask`의 `ShellExecuteW` 두 곳에 반환값(<=32) 검사 + `browser-open-FAILED` 로그 추가.
- **방지 원칙**:
  1. 외부 사이트의 "기다림" (카운트다운, 타이머)은 브라우저 동작을 그대로 따라할 것. 즉시 POST하면 안 됨.
  2. `ShellExecuteW` 같은 외부 호출은 반환값을 검사하고 실패를 로그에 남길 것.

## v1.6.8 실수 기록 (2026-12-02)
- **증상**: v1.6.7에서 60초 대기(`WAIT-TIMER 60s`)가 동작했는데도 `FAILED-no-direct-link`로 실패.
- **원인**: 카운트다운은 세션 쿠키에 묶여 있는데, GET(`DownloadBuffer`)과 POST(별도 WinHttp 세션)가 쿠키를 공유 안 함. POST는 쿠키 없이 새 세션으로 가서 서버가 "아직 안 기다린 세션"으로 보고 직링을 안 줌.
- **수정**: (1) `HttpEngine::DownloadBuffer`에 `outCookies` 파라미터 추가 — 응답의 Set-Cookie를 `name=value; ...` 형태로 반환. (2) `Resolve1Fichier`에서 GET 쿠키를 받아 `HttpEngine::PostBuffer`로 POST (기존 raw WinHttp POST 블록을 PostBuffer 호출로 교체).
- **빌드 실수**: GET 교체 시 if문 본문이 중복으로 남아 C2059 105개 에러. 라인 슬라이스 교체 시 본문까지 포함되는지 확인할 것 (중괄호 개수 대조).
- **방지 원칙**:
  1. 외부 사이트 흐름을 흉내낼 때는 대기 타이머와 세션 쿠키를 함께 옮길 것. 둘 중 하나만으로는 안 됨.
  2. 라인 슬라이스 교체 시 교체 대상 문의 본문(body)까지 포함되는지 확인하고, 빌드 전 중괄호 개수를 대조할 것.

## v1.7.0 filecrypt 컨테이너 지원 (2026-12-02)
- **기능**: filecrypt.cc 컨테이너 URL을 붙여넣으면 안의 여러 파일(43개, 208.77GB)을 순서대로 다운로드. 순차 다운로드 (dependsOnId 체인).
- **핵심 제약 (검증됨)**: filecrypt.cc는 브라우저가 아닌 클라이언트를 Cloudflare 403으로 막음. VM은 물론 PC에서 curl로 가져와도 403. 그래서 프로그램은 컨테이너를 직접 못 읽고, 브라우저+확장 프로그램을 통해서만 가능.
- **흐름**: (1) `OnNewDownload`에서 `filecrypt.cc/Container/` 감지 → 다운로드 태스크를 만들지 않고 `#easydownload` 해시를 붙여 브라우저로 열기. (2) 확장 프로그램 content.js가 컨테이너 페이지에서 `/Link/...` 43개 + 파일명 + 크기 추출 → background.js로 전송. (3) background.js가 `/Link/...`를 백그라운드 탭으로 하나씩 열어 filekeeper.net으로 이동. (4) content.js가 filekeeper.net/download에서 5초 카운트다운 후 "Free download" 버튼 자동 클릭. (5) 기존 다운로드 인터셉터가 브라우저 다운로드를 가로채서 실제 URL을 EasyDownload로 전송 (group 태그 포함). (6) EasyDownload가 같은 group의 태스크를 dependsOnId로 엮어 순차 다운로드.
- **주의점**:
  - `/Link/...` URL은 주소창 직접 입력 시 404. 컨테이너 페이지에서 클릭해야만 filekeeper.net으로 넘어감 (referer/JS 기반).
  - filekeeper.net의 "Free download" 버튼은 href가 없음. 정적 URL 추출 불가 — 버튼 클릭 후 브라우저가 시작하는 다운로드 요청을 가로채야 함.
  - 파일명 옆 "filekeeper.net" 링크는 가짜 (공통 호스트 주소). 실제 링크는 각 행의 "Download" 버튼 href (`/Link/XXXX.html`).
  - 43개 × (탭 열기 + 5초 대기)라 링크 해석에만 3~4분 소요. 순차라 시간 걸림.
  - 확장 프로그램 변경 후 Chrome에서 확장 프로그램을 다시 로드해야 새 content.js/background.js가 적용됨.
- **변경 파일**: `src/core/LocalServer.h/.cpp` (DownloadRequest.group), `src/ui/MainWindow.h/.cpp` (m_groupLastTaskId 체인 + OnNewDownload filecrypt 감지), `extension/content.js` (컨테이너 추출 + filekeeper 자동 클릭), `extension/background.js` (filecrypt 큐 + group 태깅), `extension/manifest.json` (1.7.0), `src/easydownload.rc` (1.7.0.0).
- **빌드**: EasyDownload.exe 943,616 bytes, v1.7.0.0, 오류 0개. Setup 27,439,576 bytes.
- **미검증**: "Free download" 클릭 후 실제 다운로드 URL 형태 (GET인지 POST인지). POST면 기존 인터셉터가 우회(BYPASS)하므로 EasyDownload로 안 넘어올 수 있음. 테스트 시 확인 필요.

## v1.7.1 (2026-12-02) - 1fichier 직링 호스트 접두사 + 광고 팝업 2차 차단

### 실수/원인
- **1fichier 직링 정규식이 `a-`만 허용해서 POST가 직링을 받아왔는데도 못 찾음**: v1.6.8(쿠키 공유) 이후에도 `FAILED-no-direct-link`가 계속됨. curl로 직접 재현해 보니 POST 응답(HTTP 200, 8,402 bytes)에 직링이 **있었음** — `http://o-7.1fichier.com/c1288276383` ("Start your download" 버튼). 정규식 `a-[0-9]+\.1fichier\.com`은 `o-7`을 매칭 못 함. **교훈: 직링 호스트 접두사를 하드코딩하지 말 것. 1fichier는 a-/o- 등 여러 접두사를 쓴다.**
- **1fichier GET 응답에 Set-Cookie가 아예 없음** (curl로 헤더 전수 확인: nginx, no-cache, CSP 등만 있고 Set-Cookie 0개). 카운트다운은 순수 클라이언트 JS(`var ct`, `ctt()`)이고 서버는 IP+시간으로 추적하는 것으로 보임. v1.6.8 쿠키 공유는 해가 없지만 유지해도 무방 (쿠키가 없으면 빈 문자열로 POST).
- **광고 팝업이 파일마다 반복됨**: v1.7.1(확장)에서는 filekeeper 페이지의 `window.open`만 차단했는데, 팝업은 filecrypt 컨테이너 페이지에서 `/Link/`를 열 때도 뜸. 그래서 파일 43개마다 광고창+다운로드창이 뜸.

### 수정
- `LinkExtractor.cpp`: 직링 정규식 `a-[0-9]+` → `[a-z]-[0-9]+` (o-7 등 모든 단일 문자 접두사 허용).
- `content.js`: filecrypt 컨테이너 페이지에도 `window.open` 차단 추가 (filekeeper/filecrypt URL과 진짜 파일 확장자만 허용).
- `background.js`: 팝업 탭을 `onCreated`에서 1초 후 즉시 닫도록 변경 (기존: advance/finish 때만 닫음 — 다운로드가 안 넘어오면 팝업이 쌓임).
- 버전: exe 1.7.1.0, 확장 1.7.2.

### 빌드
- EasyDownload.exe 943,616 bytes, v1.7.1.0, 오류 0개. Setup `EasyDownload_v1.7.1_Setup.exe` 27,399,602 bytes.

### 미검증
- filekeeper "Free download" 클릭 후 다운로드가 GET인지 POST인지 **확인 중** (브라우저 태스크로 클릭 테스트 진행). POST면 기존 인터셉터가 우회하므로 EasyDownload로 안 넘어옴 — 이게 filecrypt 다운로드가 안 되는 원인일 가능성 높음.
- **확장 프로그램은 PC에 3곳**: `extension\`(소스) + `bin\Release\extension\` + `C:\Program Files\EasyDownload\extension\` (Chrome이 실제로 로드하는 곳). **세 곳 모두 동기화할 것.** v1.7.1에서 설치 위치를 빼먹어 새로고침해도 버전이 안 올라감 (사용자가 로드 위치를 직접 알려줌). 또, 첫 scp에서 background.js가 설치 위치에 제대로 안 들어간 적 있음 — **복사 후 findstr로 내용까지 확인할 것** (Select-String은 인코딩 문제로 빈 결과 낼 수 있음).

## v1.7.2 (2026-12-02) - JIT resolve 시 파일명만 바꾸고 저장 경로를 안 바꾼 버그

### 실수/원인
- **1fichier 다운로드가 완료됐는데 파일명이 `download.bin`으로 남음**: 로그는 `FILENAME url=007 - RACING.pkg` + `DIRECT-LINK-FOUND(o-7)` + `DownloadDirectStream 200`까지 정상이었는데, 저장된 파일명이 원래 파일명으로 안 바뀜. **원인**: `DownloadTask.cpp` JIT resolve 블록(라인 ~843)이 `m_filename = fresh.filename`만 하고 `m_savePath`를 안 고침. 파일은 `CreateFileW(m_savePath)`로 만드는데, `m_savePath`는 태스크 생성 시 `download.bin`으로 정해져 있었음. 헤드 콜백(라인 ~942)은 `m_savePath`도 같이 고치지만, 그때는 이미 `m_filename`이 `007 - RACING.pkg`(generic 아님)라 조건이 안 맞아서 스킵됨. **교훈: 파일명을 바꾸는 곳은 `m_savePath`도 함께 바꿀 것. 파일 생성은 `m_savePath` 기준이다.**
- **filekeeper 파일 1개가 사용자 클릭 없이 다운로드됨**: 확장 프로그램 content.js가 filekeeper 페이지에서 "Free download"를 자동 클릭하고 인터셉터가 EasyDownload로 넘긴 것 (설계된 동작). 브라우저 태스크에서는 버튼 클릭이 무반응으로 보였으나, 실제 사용자 크롬에서는 자동 클릭이 동작해 1개 파일이 넘어옴.

### 수정
- `DownloadTask.cpp` JIT resolve 블록: `m_filename` 변경 시 `m_savePath`도 `dir + "\" + m_filename`으로 함께 갱신.
- 버전: exe 1.7.2.0 (확장은 1.7.2 유지).

### 빌드
- EasyDownload.exe 944,128 bytes, v1.7.2.0, 오류 0개. Setup `EasyDownload_v1.7.2_Setup.exe` 27,407,909 bytes.

### 미검증
- v1.7.2 설치 후 1fichier 파일 페이지 다시 다운로드 → `007 - RACING.pkg` 이름으로 저장되는지 확인 필요.

## v1.7.3 (2026-12-02) — 1fichier 무료 다운로드 쿨다운 자동 대기
- **⭐ 1fichier 쿨다운 자동 대기 (v1.7.3)**: 사용자가 02:44에 받은 파일을 03:00에 다시 붙여넣자 프로그램이 60초 대기 후 카운트다운 있는 웹페이지를 브라우저로 띄움 (사용자: "내가 직접 다운로드 버튼 누르라는거야?").
- **원인**: 1fichier 무료 다운로드는 같은 IP에서 연속 다운로드 시 `wait N minutes` 쿨다운을 부과함. 이번 로그: `[3:0:49] Resolve1Fichier WAIT url=WAIT:1` (1분 쿨다운). 프로그램이 쿨다운을 감지하고 `WAIT:1`을 반환만 하고 즉시 포기 → 파일 페이지 URL로 DownloadDirectStream 시도 → Cloudflare-BLOCKED → 브라우저 오픈 (수동 클릭 유도). **버튼 클릭이 필요한 게 아니라 프로그램이 쿨다운을 안 기다린 것이 원인.**
- **수정**: `Resolve1Fichier` POST 부분을 최대 3회 루프로 변경. 쿨다운 감지 시 N분(최대 10분) 중단 가능하게 대기한 뒤 POST를 다시 보내 직링 재시도. 직링이 나오면 정상 진행. 브라우저를 열지 않음.
- **교훈: 외부 사이트가 "기다리라"고 할 때는 기다렸다가 재시도할 것 — 포기하고 브라우저로 넘기면 사용자가 직접 클릭해야 하는 것처럼 보임.**
- **빌드**: EasyDownload.exe 944,640 bytes, v1.7.3.0, 오류 0개. **Setup**: `EasyDownload_v1.7.3_Setup.exe` 27,388,844 bytes.
- PENDING USER TEST: v1.7.3 설치 후 1fichier 파일 페이지 다시 다운로드 → 60초 대기 + 1분 쿨다운 자동 대기 후 `007 - RACING.pkg` 이름으로 저장되는지 확인. 브라우저가 안 떠야 함.

## v1.7.4 (2026-12-02) — 대기 시간 표시 (사용자 요청)
- **⭐ 대기 시간 표시 (v1.7.4, 사용자 요청)**: 1fichier 카운트다운/쿨다운 대기 중 프로그램이 멈춘 것처럼 보여서 사용자가 "남은 시간을 표시해줘야 멈춘건지 기다리는건지 얼마나 기다려야할지 아니까 표시해줘" 요청.
- **수정**: (1) `TaskStatus::Waiting` + `WaitKind`(Countdown/Cooldown) 추가. (2) `DownloadTask::SetWaitProgress(remainingSec, kind)` / `ClearWait()` — 대기 중 상태를 Waiting으로, 끝나면 Connecting으로 복귀. (3) `GetStatusString()`이 Waiting일 때 `대기 중 (카운트다운 45초 남음)` / `대기 중 (쿨다운 1분 5초 남음)` 형태로 표시 (60초 이상은 분+초). (4) `LinkExtractor::ResolveLink`/`Resolve1Fichier`에 `onWait(remainingSec, kind)` 콜백 추가 — 카운트다운 루프와 쿨다운 루프에서 매초 호출. (5) DownloadTask의 JIT resolve와 재시도 resolve 두 곳에서 콜백 연결 + resolve 끝나면 ClearWait. 목록은 250ms마다 갱신되므로 남은 시간이 초 단위로 줄어드는 게 보임.
- **빌드**: EasyDownload.exe 949,248 bytes, v1.7.4.0, 오류 0개. **Setup**: `EasyDownload_v1.7.4_Setup.exe` 27,420,402 bytes.
- PENDING USER TEST: v1.7.4 설치 후 1fichier 다운로드 → 상태 열에 `대기 중 (카운트다운 45초 남음)` → `대기 중 (쿨다운 1분 남음)`이 초 단위로 줄어드는지, 끝나면 다운로드가 시작되는지 확인.

## v1.7.3 확장 (2026-12-02) — filecrypt 탭 닫으면 전체 중단
- **⭐ filecrypt 탭 닫으면 전체 중단 (확장 v1.7.3, 사용자 요청)**: 사용자가 filekeeper 창을 닫았는데도 확장 프로그램이 계속 다음 /Link/를 띄움 (사용자: "아왜 계속 다음 다운로드 링크 띄우는거야 창도 닫았는데? 확장프로그램에서 하는건가?"). **원인**: filecrypt 90초 안전 타이머가 탭 닫힘을 몰라서 계속 `filecryptAdvance()`를 호출해 다음 링크를 열었음. `chrome.tabs.onRemoved` 리스너는 `tabVideos`만 지우고 filecrypt 흐름을 안 멈췄음.
- **수정**: `background.js`의 `onRemoved` 리스너에 filecrypt 중단 추가 — 닫힌 탭이 현재 filecrypt 탭(`filecryptState.tabId`)이면 `filecryptFinish("user closed the filekeeper tab")`로 전체 컨테이너 실행 중단 (타이머 해제 + 팝업 닫기). 확장 프로그램이 직접 닫는 경우(`filecryptAdvance`/`filecryptFinish`는 `tabId`를 null로 먼저 지움)는 트리거 안 됨.
- **확장 버전 1.7.3** (manifest 1.7.2 → 1.7.3). 세 곳 모두 동기화 + findstr 확인. chrome://extensions에서 다시 로드 필요.
- **미해결**: filecrypt 컨테이너의 filekeeper 다운로드가 시작되지 않는 문제 — 브라우저 태스크가 사용자 크롬 탭을 못 봐서 ("This window has no open tabs") 버튼 상태를 직접 확인 못 함. 사용자가 filekeeper 페이지에서 "Free download" 버튼을 직접 눌렀을 때 크롬 다운로드가 시작되는지 확인 필요.

## v1.7.4 확장 (2026-12-02) — filecrypt 백그라운드 탭에서 카운트다운이 안 돌아감 (진짜 원인)
- **⭐ filecrypt 다운로드가 시작 안 되는 진짜 원인 (확장 v1.7.4)**: 사용자가 filekeeper 페이지 HTML 전체를 붙여넣음 ("이런 디자인이야"). 분석 결과: filekeeper 카운트다운은 `requestAnimationFrame(step)`으로 돌아감. **rAF는 백그라운드 탭에서 절대 호출 안 됨.** 확장 프로그램이 /Link/를 백그라운드 탭(`active: false`)으로 열었기 때문에 카운트다운이 5에서 멈추고, `showDownloadButton()`이 호출 안 돼서 "Free download" 버튼 자체가 생성 안 됨. content.js가 클릭할 버튼이 없었음. 90초 타이머만 다음 링크로 넘어감. 사용자가 직접 누르면 되는 이유: 포그라운드 탭에서는 rAF가 돌아서 버튼이 생기고, 클릭하면 POST(op=download2) → 리다이렉트 → GET → 인터셉터가 EasyDownload로 넘김. (POST 자체는 인터셉터가 우회하지만 뒤의 리다이렉트 GET이 잡힘.)
- **수정**: `filecryptOpenNext()`에서 `chrome.tabs.create({url, active: false})` → `active: true`. 탭이 보여야 카운트다운이 돌아감. 43개 파일이 하나씩 포그라운드로 뜨는 대신 다운로드가 실제로 됨 (다운로드가 넘어가면 탭 닫고 다음 파일로).
- **확장 버전 1.7.4** (manifest 1.7.3 → 1.7.4). 세 곳 모두 동기화 + findstr 확인. chrome://extensions에서 다시 로드 필요.
- PENDING USER TEST: 확장 1.7.4 로드 후 컨테이너 URL 다시 붙여넣기 → 각 파일 탭이 포그라운드로 뜨면서 카운트다운 → "Free download" 자동 클릭 → EasyDownload로 43개가 순서대로 넘어가는지 확인.

## v1.7.5 확장 (2026-12-02) — filekeeper 자동 클릭 대기 시간 30초 → 120초
- **⭐ 자동 클릭 대기 120초 (확장 v1.7.5)**: 사용자가 공유한 part01 탭을 직접 보니 카운트다운이 끝나고 "Free download" 버튼이 떠 있는데도 클릭이 안 됨. **원인**: content.js가 버튼을 30초만 기다리고 포기함. 그런데 백그라운드 탭에서는 rAF가 멈춰서 카운트다운이 안 끝나고, 탭을 포그라운드로 가져온 뒤에야 버튼이 생기는데 그때는 이미 30초가 지나서 content.js가 감시를 끊은 뒤였음. 90초 타이머만 다음 링크로 넘어가서 01, 02, 03을 다운로드도 안 하고 닫아버리고 04를 연 상태였음.
- **수정**: content.js 폴링을 30회(30초) → 120회(120초)로 연장. filecrypt 90초 타임아웃보다 길어서 탭이 살아있는 동안은 계속 버튼을 노림. 포그라운드 탭 수정(1.7.4)과 함께 동작하면 버튼이 5초 만에 생겨서 바로 클릭됨.
- **확장 버전 1.7.5**. 세 곳 동기화 + findstr 확인. Setup도 확장 1.7.5 포함하도록 다시 패키징 (27,420,982 bytes). chrome://extensions에서 다시 로드 필요.
- **중요**: 지금 돌아가는 01→04 진행은 구버전 확장으로 돌고 있어서 계속 실패함. 확장을 1.7.5로 다시 로드하면 현재 실행이 멈추고 새 코드가 적용됨. 그 뒤 컨테이너 URL을 다시 붙여넣어야 43개가 처음부터 제대로 돌아감.

## v1.8.0 내장 브라우저 WebView2 (2026-12-02) — filecrypt를 프로그램 안에서 처리
- **⭐ 내장 브라우저 (WebView2) 도입 (v1.8.0)**: 사용자가 "프로그램안에 브라우저 넣으라고 했잔 필요하면" 지시. filecrypt.cc가 Cloudflare 403으로 비브라우저 클라이언트를 막기 때문에 프로그램이 컨테이너를 직접 못 읽고, 크롬 확장 방식은 백그라운드 탭 rAF 멈춤 + 30초 포기 + 90초 폭주 문제가 있었음. **해결**: Microsoft Edge WebView2(실제 Chromium)를 프로그램 안에 내장. WebView2 Runtime은 PC에 이미 설치됨 (132.0.2957.140). SDK는 NuGet Microsoft.Web.WebView2 1.0.3240.44에서 추출 (tools\webview2\include\ + tools\webview2\x64\WebView2Loader.dll/.lib). vcxproj에 include/lib 경로 + WebView2Loader.dll.lib 추가, PostBuild에서 WebView2Loader.dll을 bin\Release로 복사.
- **새 파일 src\core\EmbeddedBrowser.h/.cpp**: "EasyDownload 브라우저" 팝업 창에 WebView2를 띄움. 컨테이너 URL → JS로 /Link/ 43개 추출 → 각 /Link/로 이동 (filekeeper.net/download로 리다이렉트) → 1초 폴링으로 "Free download" 버튼 클릭 (rAF가 실제 브라우저 창이라 동작함) → DownloadStarting 이벤트에서 다운로드 URL + 쿠키(CookieManager)를 받아 WM_EXT_DOWNLOAD로 메인 윈도우에 전달 (기존 확장 경로와 동일한 처리, 그룹 체인 유지). 완료 시 창 닫고 알림.
- **빌드 교훈**: (1) `std::function` 쓰려면 `<functional>` include 필요. (2) **DownloadStarting은 ICoreWebView2_4, CookieManager는 ICoreWebView2_2에 있음** (기본 ICoreWebView2에 없음) — QueryInterface(ComPtr::As)로 가져올 것. 처음 빌드에서 9개 에러 남.
- **MainWindow 변경**: OnNewDownload에서 filecrypt 컨테이너 URL이면 외부 크롬 ShellExecute 대신 `EmbeddedBrowser::Instance().StartContainer(m_hWnd, url)` 호출.
- **빌드**: EasyDownload.exe 994,304 bytes, v1.8.0.0, 오류 0개. Setup `EasyDownload_v1.8.0_Setup.exe` 27,798,146 bytes (+ `~/workspace/` 복사본). WebView2Loader.dll 159,320 bytes가 bin\Release에 포함됨.
- **PENDING USER TEST**: v1.8.0 설치 후 컨테이너 URL 붙여넣기 → 프로그램 안에 브라우저 창이 뜨고, 43개가 순서대로 EasyDownload로 넘어가는지, 크롬 확장 없이 되는지 확인. (확장은 이제 filecrypt에 안 쓰임. 단, 기존 다운로드 인터셉터 확장은 1fichier/일반 다운로드용으로 여전히 유효.)


## v1.8.1 리스트 삭제 시 .egpart 생성 방지 + 다운로드창 자동닫기 설정 (2026-12-02)
- **⭐ 리스트 삭제 시 .egpart 파일이 새로 생기던 문제 (사용자 보고)**: 메인창 다운로드 리스트에서 항목을 지우면 폴더에 `.egpart` 파일이 생김. **원인**: `DownloadManager::DeleteTask`가 백그라운드 스레드에서 `target->Cancel()`을 부르는데, `DownloadTask::Cancel()`이 `SaveResumeState()`를 호출해서 이어받기 상태 파일을 새로 만들어버림. `deleteFileOnDisk=false`로 지우면(리스트에서만 삭제) 그 파일이 안 지워지고 남음. 다운로드 중에 만들어진 .egpart와는 별개로, 삭제 동작 자체가 새 파일을 만드는 게 문제였음.
- **수정**: `DownloadTask`에 `m_suppressResumeSave` 플래그 + `SuppressResumeSave()` 추가. `SaveResumeState()` 시작 부분에서 플래그가 켜져 있으면 즉시 리턴. `DeleteTask`에서 `Cancel()` 전에 `SuppressResumeSave()` 호출. 워커 스레드 안의 SaveResumeState 호출(중단/일시정지 경로)도 같은 플래그로 막혀서 삭제 시에는 어떤 경로로도 .egpart가 새로 안 생김. 이미 다운로드 중에 만들어진 .egpart는 그대로 둠 (이어받기/복구용).
- **⭐ 설정에 '다운로드 완료 시 다운로드창 자동닫기' 추가 (사용자 요청)**: Settings에 `AutoCloseDownloadWindow` (기본값 off, config.ini General 섹션에 저장) 추가. 설정 대화상자 일반 탭에 체크박스 추가 (그룹박스 높이 54→72, 설명문 아래로 이동). 체크하면 각 다운로드 진행 창의 '완료 시 닫기' 체크박스가 체크된 상태로 뜸 (`DownloadProgressDialog` 초기화 시 설정값 반영, 꺼져 있으면 이전 창에서 쓴 값 유지).
- **빌드**: EasyDownload.exe 994,816 bytes, v1.8.1.0, 오류 0개. Setup `EasyDownload_v1.8.1_Setup.exe` 27,756,865 bytes (+ `~/workspace/` 복사본).
- **PENDING USER TEST**: v1.8.1 설치 후 (1) 다운로드 리스트에서 항목 삭제 → 폴더에 .egpart 파일이 새로 안 생기는지, (2) 설정에서 '다운로드 완료 시 다운로드창 자동닫기' 체크 → 새 다운로드 창의 체크박스가 체크된 상태로 뜨는지, 완료 시 창이 자동으로 닫히는지 확인.


## v1.8.2 다운로드 리스트 Ctrl+A 전체선택 (2026-12-02)
- **⭐ Ctrl+A 전체선택 (사용자 요청)**: 다운로드 리스트에서 Ctrl+A를 눌러도 아무 일도 안 일어남. **원인**: Win32 ListView는 Ctrl+A를 기본적으로 처리하지 않고, `MainWindow`의 `LVN_KEYDOWN` 핸들러도 Delete 키만 처리하고 있었음.
- **수정**: `LVN_KEYDOWN`에 Ctrl+A 분기 추가 — `wVKey == 'A'` + `GetAsyncKeyState(VK_CONTROL)` 확인 시 `ListView_GetItemCount`만큼 `ListView_SetItemState(..., LVIS_SELECTED)`로 전체 선택. 이제 Ctrl+A 후 Delete 키로 전체 삭제 가능.
- **빌드**: EasyDownload.exe 994,816 bytes, v1.8.2.0, 오류 0개. Setup `EasyDownload_v1.8.2_Setup.exe` 27,760,543 bytes + `EasyDownload_v1.8.2_Setup.zip` 27,513,022 bytes (프로젝트 폴더 + `~/workspace/` 복사본, v1.8.1 파일은 삭제). GitHub 릴리즈 v1.8.2 배포 완료 (커밋 0119a6d, 태그 v1.8.2, 에셋 2개).
- **PENDING USER TEST**: v1.8.2 설치 후 다운로드 리스트에서 Ctrl+A → 전부 선택되는지, Delete 키로 전체 삭제되는지 확인.


## v1.8.3 설정 저장 버벅임 수정 (2026-12-02)
- **⭐ 설정 저장 버벅임 (사용자 보고)**: 설정 화면에서 확장자 하나 추가하고 저장만 눌렀는데 저장이 버벅임. **원인**: `Settings::Save()`가 매번 `SetAutoStartWithWindows()`를 부르고, 설정 대화상자 IDOK도 한 번 더 부름 — `SetAutoStartWithWindows()`는 매번 `schtasks /create|delete` 프로세스를 띄우고 최대 5초까지 `WaitForSingleObject`로 기다림. 즉 저장 한 번에 schtasks를 **두 번** 실행해서 최대 10초까지 UI가 멈춤. INI 저장은 빠르지만 schtasks가 느린 것.
- **수정**: `Settings`에 `m_autoStartSystemState` 추가 (시스템에 실제 적용된 자동 시작 상태). `Load()`에서 로드한 값으로 초기화. `SetAutoStartWithWindows()`는 `enable == m_autoStartSystemState`면 schtasks/레지스트리 작업을 건너뛰고 멤버만 갱신. 값이 실제로 바뀔 때만 schtasks 실행. 이제 확장자만 바꾸고 저장하면 schtasks가 안 뜸.
- **빌드**: EasyDownload.exe 994,816 bytes, v1.8.3.0, 오류 0개. Setup `EasyDownload_v1.8.3_Setup.exe` 27,733,109 bytes + `EasyDownload_v1.8.3_Setup.zip` 27,486,825 bytes (프로젝트 폴더 + `~/workspace/` 복사본, v1.8.2 파일 삭제). GitHub 릴리즈 v1.8.3 배포 완료 (커밋 5abf655, 태그 v1.8.3, 릴리즈 id 465671464, 에셋 2개).
- **⚠️ 미해결 — v1.8.2 삭제 시 크래시 (0xc0000409)**: 사용자가 Ctrl+A+Delete 후 크래시 보고. 윈도우 이벤트 로그 확인: easydownload.exe v1.8.2.0, 예외 코드 0xc0000409 (STATUS_STACK_BUFFER_OVERRUN), 오프셋 0x946f1, 2026-12-02 09:55:28. WER 보고서에는 스택 트레이스/덤프 없음. **대응**: 크래시 덤프 수집 설정 완료 (`HKLM\...\LocalDumps\easydownload.exe`, DumpFolder=%LOCALAPPDATA%\CrashDumps, DumpCount=5, DumpType=2). 다음 크래시 시 덤프로 정확한 위치 확인 예정. PENDING: 사용자가 삭제할 때 어떤 항목(다운로드 중인지, 몇 개, 진행 창이 열려 있었는지)인지 확인 필요.
- **PENDING USER TEST**: v1.8.3 설치 후 설정에서 확장자 추가하고 저장 → 버벅임 없이 바로 저장되는지 확인.


## v1.8.4 대량 삭제 시 크래시 수정 (2026-12-02)
- **⭐ 삭제 시 크래시 (사용자 보고, 0xc0000409)**: 70여 개 파일을 Ctrl+A로 전체 선택 후 삭제하면 프로그램이 뻗음. 다운로드 중인 것은 없었음. 윈도우 이벤트 로그: easydownload.exe v1.8.2.0, 예외 코드 0xc0000409 (STATUS_STACK_BUFFER_OVERRUN), 오프셋 0x946f1, 2026-12-02 09:55:28. WER 보고서에 스택 트레이스/덤프 없음.
- **원인 (코드 분석)**: `DownloadTask::Start()`가 스레드 안전하지 않음. 삭제 시 항목마다 분리 스레드가 `Cancel()` -> `m_onStatusChanged` -> `CheckQueue()`를 동시에 부르고, 대기 중(Queued)인 작업이 있으면 여러 스레드가 같은 작업에 `Start()`를 동시에 호출. `m_mainThread`를 두 번 만들면 첫 번째 joinable 스레드 객체가 소멸되면서 `std::terminate()` -> abort -> 크래시(0xc0000409). `m_status`는 atomic이지만 검사가 `Downloading`만 보고 `Connecting`은 안 막아서 두 번째 호출도 진행됨.
- **수정**: (1) `DownloadTask`에 `m_startMutex` 추가, `Start()` 전체를 락으로 보호. (2) `Start()` 진입 시 `Downloading` 또는 `Connecting`이면 즉시 반환 (중복 시작 차단). (3) 소멸자 `~DownloadTask()`에 자기 스레드 join 방지 가드 추가 (`WaitForExit()`와 동일 조건). 참고: `CheckQueue()`는 `Start()` 전에 상태를 `Connecting`으로 바꾸므로 같은 작업에 대한 재귀 호출은 없음 (데드락 없음).
- **빌드**: EasyDownload.exe 995,328 bytes, v1.8.4.0, 오류 0개. Setup `EasyDownload_v1.8.4_Setup.exe` 27,670,961 bytes + `EasyDownload_v1.8.4_Setup.zip` 27,423,753 bytes (프로젝트 폴더 + `~/workspace/` 복사본, v1.8.3 파일 삭제). GitHub 릴리즈 v1.8.4 배포 완료 (커밋 1ceed30, 태그 v1.8.4, 릴리즈 id 465678537, 에셋 2개).
- **PENDING USER TEST**: v1.8.4 설치 후 70개 파일 전체 선택(Ctrl+A) + 삭제 → 크래시 없이 삭제되는지 확인. 만약 또 터지면 %LOCALAPPDATA%\CrashDumps에 생긴 덤프 파일로 정확한 위치 분석 예정 (덤프 수집은 v1.8.3 작업 때 설정 완료).


## v1.8.5 filecrypt 파일명에 호스트/용량 붙는 문제 수정 (2026-12-02)
- **⭐ 파일명 오염 (사용자 보고)**: filecrypt 컨테이너(43개 파일) 다운로드 후 파일명이 `Game.part01.rarfilekeeper.net5.00 GB`처럼 됨. 파일명 뒤에 호스트(filekeeper.net) + 용량(5.00 GB)이 그대로 붙음.
- **원인**: `EmbeddedBrowser::OnContainerLoaded()`의 링크 추출 JS가 파일명을 행 텍스트(`row.textContent`)에서 가져옴. filecrypt 페이지의 행 텍스트는 파일명+호스트+용량이 공백 없이 이어붙은 형태라 (예: `Game.part01.rarfilekeeper.net5.00 GB`) 그대로 파일명이 됨. `DownloadStarting`에서 이 displayName을 우선 사용(`m_pendingName`)하고, 메인 창의 `SanitizeFilename`은 불법 문자만 제거해서 뒤의 쓰레기를 못 자름.
- **수정**: 링크 추출 JS에 정규식 추가 — 이름에서 알려진 확장자까지만 남김 (`/^(.*?\.(?:tar\.gz|tar\.bz2|tar\.xz|tar\.zst|...|rar|zip|7z|...|001|...|010))/i`). 복합 확장자(tar.gz 등)는 alternation 앞쪽에 배치해서 잘리지 않게 함. Node.js로 검증: `Game.part01.rarfilekeeper.net5.00 GB` -> `Game.part01.rar`, `archive.tar.gzfilekeeper.net1.00 GB` -> `archive.tar.gz`, `Launcher.rar155.57 MB` -> `Launcher.rar`, 확장자 없는 이름(`Download`)은 그대로 둠.
- **빌드**: EasyDownload.exe 996,352 bytes, v1.8.5.0, 오류 0개. Setup `EasyDownload_v1.8.5_Setup.exe` 27,711,749 bytes + `EasyDownload_v1.8.5_Setup.zip` 27,463,626 bytes (프로젝트 폴더 + `~/workspace/` 복사본, v1.8.4 파일 삭제). GitHub 릴리즈 v1.8.5 배포 완료 (커밋 1222bdf, 태그 v1.8.5, 릴리즈 id 465686191, 에셋 2개).
- **주의**: 이미 받은 43개 파일의 잘못된 이름은 이 수정으로 안 고쳐짐 (이미 저장된 파일). 사용자가 직접 지우거나, Muse가 일괄 이름 바꾸기 스크립트로 정리 가능 (다운로드 폴더 위치 필요).
- **PENDING USER TEST**: v1.8.5 설치 후 filecrypt 컨테이너 다운로드 → 파일명이 `Game.part01.rar`처럼 깨끗하게 나오는지 확인.
## v1.7.6 확장 (2026-12-03) — javideo.net HLS 감지
- **증상 (사용자 보고)**: javideo.net 동영상 페이지에서 EasyDownload 확장 프로그램이 영상 주소를 못 가져옴.
- **원인**: javideo 영상은 정적 페이지에 없음. Play → iframe `play.javideo.net/embed/{uuid}` 삽입 → 임베드 JS가 `GET /api/playlist-token/{uuid}`로 토큰을 받아 `/v/{token}` HLS 매니페스트를 로드. 매니페스트 URL에 `.m3u8` 확장자가 없고, 서버가 `application/vnd.apple.mpegurl` Content-Type도 안 보내주는 것으로 보임 (플레이어 JS가 소스 타입을 직접 지정). 그래서 background.js의 URL 매칭(`.m3u8`)도, Content-Type 매칭도 둘 다 빗나감. 직접 API 호출은 Cloudflare 403 (WinHTTP 불가) — 반드시 실제 브라우저(확장 프로그램) 경유.
- **수정 (background.js)**: `onResponseStarted`의 `isPlaylist` 판정에 `url.includes("play.javideo.net/v/")` 추가 → `/v/{token}` 매니페스트를 HLS로 인식해 앱 HlsDownloader로 넘김. `parseM3u8Variants`는 javideo URL일 때만 `fetch`에 `credentials: "include"`를 넣어 쿠키(cf_clearance)를 보내 Cloudflare를 통과 (다른 사이트 fetch는 건드리지 않음).
- **버전**: 확장 manifest 1.7.5 → 1.7.6. background.js + manifest.json을 3곳에 동기화 완료 (소스 extension/ + bin\Release\extension/ + 설치 위치 C:\Program Files\EasyDownload\extension/).
- **PENDING USER TEST**: 크롬에서 확장 프로그램 다시 로드(chrome://extensions → 새로고침) → javideo 페이지에서 Play → 다운로드 버튼이 뜨는지, 눌러서 HLS 다운로드가 시작되는지 확인.
- **빌드 (v1.8.6)**: 앱 버전 1.8.5 → 1.8.6 (easydownload.rc 4곳). MSBuild Release/x64 오류 0/경고 0. EasyDownload.exe 996,352 bytes, FileVersion 1.8.6.0. Setup `EasyDownload_v1.8.6_Setup.exe` 27,688,111 bytes + `EasyDownload_v1.8.6_Setup.zip` 27,440,030 bytes (프로젝트 폴더, 구 v1.8.5 파일 삭제).

## v1.8.7 확장 1.7.7 (2026-12-03) — javideo.net 감지 2차 수정
- **증상**: v1.8.6(확장 1.7.6) 설치 + 확장 새로고침 후에도 javideo 영상이 목록에 안 뜸.
- **원인 추정**: webRequest(`/v/` 패턴)만으로는 부족했음. 임베드 플레이어의 `<video>`는 `<hlsjs-video>` 커스텀 엘리먼트의 shadow DOM 안에 있어 `querySelector("video")`로 안 보이고, currentSrc는 blob: URL이라 다운로드 불가. 매니페스트 요청 타이밍을 놓치면 webRequest도 못 잡음.
- **수정**: (1) content.js iframe 스니퍼에 `checkHlsJsVideo()` 추가 — `<hlsjs-video>` 엘리먼트의 `source` 프로퍼티(`{src: 매니페스트 URL}`)를 직접 읽어 `videoDetected`로 보고. MutationObserver + 1초 폴링으로 비동기 세팅에도 대응. (2) background.js `videoDetected` 핸들러의 `parseM3u8Variants` 호출 조건에 `play.javideo.net/v/` 추가 (재생시간/용량 계산용).
- **버전**: 확장 1.7.6 → 1.7.7, 앱 1.8.6 → 1.8.7. node --check content.js/background.js 통과. 3곳 동기화 완료. Setup `EasyDownload_v1.8.7_Setup.exe` 27,679,354 bytes + zip 27,431,256 bytes (구 v1.8.6 삭제).
- **PENDING USER TEST**: 확장 새로고침 후 javideo 페이지를 **새 탭으로** 열고 Play → 목록에 HLS 영상이 뜨는지 확인 (이미 열린 탭은 매니페스트 요청이 지나가서 못 잡을 수 있음).

## v1.8.8 확장 1.7.8 (2026-12-03) — javideo 감지 3차 수정 (상대 URL 버그)
- **증상**: v1.8.7(확장 1.7.7) 설치 + 확장 새로고침 + 새 탭 Play 후에도 목록에 안 뜸.
- **진짜 원인 (실수)**: `<hlsjs-video>`의 `source.src`는 절대 URL이 아니라 **상대 URL(`/v/{token}`)** 임. fetchToken이 `'/v/' + data.t`를 반환하기 때문. 그런데 checkHlsJsVideo가 `src.startsWith("http")`만 허용해서 상대 URL을 전부 버림 — 메시지를 아예 안 보낸 것. webRequest 경로는 절대 URL이라 괜찮았지만, 타이밍을 놓치면 못 잡음.
- **수정**: content.js checkHlsJsVideo에서 상대 URL이면 `new URL(src, location.href).href`로 절대 URL로 변환 후 보고. node --check 통과.
- **교훈**: 플레이어가 쓰는 URL이 상대 경로인지 절대 경로인지 확인하고 필터링할 것. `startsWith("http")` 필터는 상대 URL을 조용히 버린다.
- **버전**: 확장 1.7.7 → 1.7.8, 앱 1.8.7 → 1.8.8. 3곳 동기화 완료 (설치 위치 content.js에 `new URL(src` 확인, manifest 1.7.8). Setup `EasyDownload_v1.8.8_Setup.exe` 27,699,774 bytes + zip 27,452,195 bytes (구 v1.8.7 삭제).
- **PENDING USER TEST**: 확장 새로고침 후 javideo 새 탭 Play → 목록에 HLS 영상이 뜨는지 확인.

## v1.8.9 확장 1.7.9 (2026-12-03) — javideo 감지 4차 수정 (Performance API)
- **증상**: v1.8.8(확장 1.7.8)까지도 목록에 안 뜸.
- **원인 추정**: `<hlsjs-video>`의 `source` 프로퍼티가 어댑터의 private 필드(`#t`)에 위임되는 구조라, isolated-world 콘텐츠 스크립트에서 읽으면 TypeError가 나고 try/catch에 삼켜져 조용히 실패할 가능성이 큼. webRequest 경로는 타이밍을 놓치면 못 잡음.
- **수정**: content.js iframe 스니퍼에 `checkPerfHls()` 추가 — 페이지 자체의 네트워크 로그(Performance API resource entries)에서 `play.javideo.net/v/` 매니페스트 URL을 직접 찾음. shadow DOM/ private 필드와 무관하고, 이미 지나간 요청도 엔트리가 남아 있어 잡힘. MutationObserver + 1초 폴링으로 호출. 기존 checkHlsJsVideo도 유지.
- **버전**: 확장 1.7.8 → 1.7.9, 앱 1.8.8 → 1.8.9. node --check 통과. 3곳 동기화 완료 (설치 위치 content.js에 checkPerfHls 확인). Setup `EasyDownload_v1.8.9_Setup.exe` 27,695,213 bytes + zip 27,446,281 bytes (구 v1.8.8 삭제).
- **PENDING USER TEST**: 확장 새로고침 후 javideo 새 탭 Play → 목록에 HLS 영상이 뜨는지 확인. 안 되면 확장 서비스 워커 콘솔 에러 확인 필요.

## v1.8.10 (2026-12-03) — javideo 다운로드 실패 수정 (앱 isHls 판정)
- **증상**: v1.8.9에서 영상이 목록에 뜨는데 다운로드를 누르면 실패.
- **원인**: 앱(MainWindow.cpp WM_EXT_VIDEO)의 `isHls` 판정이 `info->type == L"hls"`(대소문자 구분) + URL에 `.m3u8` 포함 여부만 봤음. 확장이 보내는 type은 "HLS"(대문자)이고, javideo 매니페스트 URL(`play.javideo.net/v/{token}`)에는 `.m3u8`이 없어서 `isHls=false`가 됨. 그래서 HlsDownloader가 아니라 일반 파일 다운로드로 처리했고, 매니페스트 URL을 일반 파일로 받으려다 실패.
- **수정**: WM_EXT_VIDEO의 isHls를 type 대소문자 무시 비교 + `play.javideo.net/v/` URL 패턴 추가. WM_EXT_DOWNLOAD에도 같은 패턴 추가. HlsDownloader 자체는 URL에 `.m3u8`이 없어도 fetch+파싱이 되므로 별도 수정 불필요 (쿠키/Referer도 전달됨).
- **버전**: 앱 1.8.9 → 1.8.10 (확장 1.7.9 변경 없음). MSBuild 오류 0/경고 0. Setup `EasyDownload_v1.8.10_Setup.exe` 27,687,287 bytes + zip 27,439,587 bytes (구 v1.8.9 삭제).
- **PENDING USER TEST**: v1.8.10 설치 후 javideo 영상 다운로드 → HLS 다운로드가 시작되고 완료되는지 확인.

## v1.8.11 (2026-12-03) — javideo 다운로드 403 수정 (리다이렉트 헤더 유실)
- **증상**: v1.8.10에서 HLS로 인식은 되는데 매니페스트 요청이 403으로 실패. 로그 `%TEMP%\easydownload-debug.log` 확인: `DownloadBuffer status=403 url=https://play.javideo.net/v/{token}` (11:47, 11:51 두 번, 토큰 달라도 동일). curl/PowerShell로 같은 토큰 요청하면 302가 뜸 (초기 요청은 통과, 최종 응답이 403).
- **원인**: `play.javideo.net/v/{token}`은 302로 엣지 호스트로 리다이렉트함. WinHTTP 자동 리다이렉트(`WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS`)는 크로스 호스트 302를 따라갈 때 커스텀 Cookie/Referer 헤더를 다시 안 보내고, 엣지는 Referer 없이 403을 반환함. 브라우저는 리다이렉트 때도 Referer를 보내서 통과.
- **수정**: `HttpEngine::DownloadBuffer`를 수동 리다이렉트 처리로 교체 (최대 10홉). 각 홉마다 Referer=이전 URL, 쿠키 재전송, Set-Cookie 수집 후 다음 홉으로 전달. Location 상대/절대/프로토콜 상대 모두 해결. 기존 동작 유지 (1fichier Set-Cookie 캡처, surrit/f4s/av01 Origin, HTTP/2, 커스텀 헤더).
- **주의**: 403 원인이 TLS 지문(WinHTTP Schannel vs Chrome)이라면 이 수정으로 안 될 수도 있음. 그 경우 브라우저 경유 등 다른 방법 필요.
- **버전**: 앱 1.8.10 → 1.8.11 (확장 1.7.9 변경 없음). MSBuild 오류 0/경고 0. Setup `EasyDownload_v1.8.11_Setup.exe` 27,696,693 bytes + zip 27,449,810 bytes (구 v1.8.10 삭제).
- **PENDING USER TEST**: v1.8.11 설치 후 javideo 다운로드 → HLS 다운로드 시작/완료되는지. 안 되면 로그의 최종 status 확인.

## v1.8.12 (2026-12-03) — javideo 리다이렉트 진단용 로그 추가 (수정 아님)
- **증상**: v1.8.11(수동 리다이렉트)에서도 실패. 로그를 보니 11:57 시도에서 `DownloadBuffer status=302`까지만 찍히고 다음 홉 로그가 없음. v1.8.10(자동 리다이렉트)은 최종 403까지 찍혔는데, 수동 처리에서는 302 이후가 안 보임 → Location 읽기 실패 또는 다음 홉 send/receive 실패 가능성.
- **수정**: DownloadBuffer 리다이렉트 경로에 진단 로그 추가 — Location 헤더 값(없으면 MISSING), 다음 URL, send 실패 시 GetLastError. `%TEMP%\easydownload-debug.log`에 `DownloadBuffer-redirect` / `DownloadBuffer-next` / `DownloadBuffer-sendfail` 태그로 찍힘.
- **버전**: 앱 1.8.11 → 1.8.12 (확장 1.7.9 변경 없음, 진단용). MSBuild 오류 0/경고 0. Setup `EasyDownload_v1.8.12_Setup.exe` 27,679,622 bytes + zip 27,433,089 bytes (구 v1.8.11 삭제).
- **PENDING USER TEST**: v1.8.12 설치 후 javideo 다운로드 1회 시도 → 로그의 redirect/next/sendfail 줄 확인 후 원인 확정.

## v1.8.13 (2026-12-03) — javideo 다운로드 yt-dlp Chrome impersonation 경유
- **원인 확정**: 엣지(`o-lvuv4rkrnx.vid-snap-player.com`)가 브라우저가 아닌 TLS를 막음. 증거 3개: (1) curl에 브라우저 헤더+임베드 Referer까지 다 맞춰도 403 (nginx 403 페이지), (2) 사용자 크롬으로 엣지 URL 직접 열어도 403 (직접 내비게이션은 임베드 페이지 컨텍스트가 없어서 안 됨), (3) 앱 로그에서 리다이렉트는 되는데 엣지 요청이 ReceiveResponse 단계에서 실패. 즉 WinHTTP/curl의 TLS 지문이 문제.
- **수정**: javideo HLS(`play.javideo.net/v/`)를 네이티브 HlsDownloader(WinHTTP) 대신 yt-dlp로 우회. `DownloadTask::WorkerLoop`에서 javideo를 yt-dlp 경로로 라우팅 (유튜브와 동일 경로). `HlsDownloader::DownloadWithYtDlp`/`SingleAttempt`에 referer 파라미터 추가, javideo URL일 때 `--impersonate chrome` + `--referer` 옵션 추가. yt-dlp 2026.10.26은 impersonate 지원 확인됨.
- **버전**: 앱 1.8.12 → 1.8.13 (확장 1.7.9 변경 없음). MSBuild 오류 0/경고 0. Setup `EasyDownload_v1.8.13_Setup.exe` 27,660,603 bytes + zip 27,411,828 bytes (구 v1.8.12 삭제).
- **PENDING USER TEST**: v1.8.13 설치 후 새 탭에서 javideo Play → 다운로드 → yt-dlp가 HLS를 받아오는지 확인. 토큰은 1회용일 수 있으니 반드시 새로 감지한 영상으로 테스트.

## v1.8.13 실패 분석 (2026-12-03) — yt-dlp impersonation도 403
- **증상**: v1.8.13(yt-dlp `--impersonate chrome`) 설치 후에도 "안되". 설치된 exe 1.8.13.0 확인됨, debug log에는 12:00:46 이후 새 기록 없음(yt-dlp 경로는 DownloadBuffer를 안 타서 로그가 안 남음).
- **실증 (새 토큰으로 직접 테스트)**:
  1. 브라우저에서 `/api/playlist-token/{uuid}` 열어 새 토큰 발급받음 (12:18) → `https://play.javideo.net/v/{새토큰}`.
  2. PC에서 `yt-dlp --impersonate chrome --referer {embed}` 로 새 매니페스트 URL에 `--list-formats` → **HTTP 403 Forbidden**. impersonation만으로는 안 됨.
  3. 진짜 크롬으로 새 매니페스트 URL을 직접 열어도(네비게이션) → 302로 엣지 이동 후 **nginx 403**. 브라우저도 직접 열면 안 됨.
  - **결론**: 매니페스트 URL은 임베드 페이지 안에서 fetch/XHR로 가져올 때만 됨. 직접 네비게이션, yt-dlp, curl, WinHTTP 전부 403. (Sec-Fetch-Dest/Referer/쿠키 컨텍스트가 임베드 fetch일 때만 허용되는 것으로 보임.)
- **교훈**: impersonation은 TLS 지문만 흉내낼 뿐, 엣지가 요구하는 임베드-page fetch 컨텍스트(Sec-Fetch + Referer + 쿠키)는 재현 못 함. 매니페스트는 반드시 브라우저 안에서 가져와야 함.

## v1.8.14 (2026-12-03) — yt-dlp 로깅 추가 (진단용, 미배포)
- **변경**: HlsDownloader yt-dlp 경로에 디버그 로그 추가 (yt-dlp 커맨드라인 + 캡처된 stderr를 `%TEMP%\easydownload-debug.log`에 기록). `DownloadWithYtDlp` CreateProcessW 직전에 `yt-dlp cmd=` 로그. (stderr 로그는 pOutError=capturedError 라인을 못 찾아서 미적용 — cmd 로그만 들어감.)
- **버전**: 앱 1.8.14.0 빌드 완료(0오류/0경고). Setup은 만들지 않음 — v1.8.15가 곧바로 나와서 1.8.14는 건너뜀.

## v1.8.15 (2026-12-03) — 확장 프로그램이 매니페스트 내용을 브라우저에서 가져와 앱에 전달 (확장 1.7.10)
- **방식**: 매니페스트는 브라우저 안에서만 읽히므로, 확장 프로그램이 다운로드 클릭 시점에 매니페스트 URL을 브라우저 fetch(`credentials: "include"`, 15초 타임아웃)로 직접 가져와 그 텍스트를 `/video` POST에 `playlistContent`로 함께 보냄. 앱은 매니페스트 URL을 직접 fetch하지 않고 이 텍스트를 파싱해서 세그먼트 URL을 얻음.
- **앱 변경**:
  - `LocalServer.h` `VideoDetectedInfo.playlistContent` 추가; `LocalServer.cpp` /video 핸들러에서 파싱 (ExtractJsonString은 `\n`/`\uXXXX` 언이스케이프 지원 — 매니페스트 텍스트 정상 디코딩됨).
  - `DownloadTask.h` `m_playlistContent` + Get/Set; `DownloadManager::AddTask`에 `playlistContent` 선택 파라미터 추가 (task Start 전에 설정 — race 방지); `MainWindow.cpp` WM_EXT_VIDEO에서 전달.
  - `DownloadTask::WorkerLoop`: javideo는 `playlistContent`가 있을 때만 네이티브 HLS로 가고, 없을 때만 yt-dlp로 감 (`isJavideo = ... && m_playlistContent.empty()`).
  - `HlsDownloader`: `ParsePlaylist`의 파싱 본문을 `ParsePlaylistContent(playlistUrl, content, ...)`로 분리. `DownloadHlsStream`에 `preFetchedContent` 선택 포인터 추가 (있으면 그걸 파싱, 없으면 기존처럼 fetch). `DownloadHlsStreamFromContent` 래퍼 추가. WorkerLoop는 `DownloadHlsStream(..., tokenRefresher, m_playlistContent.empty() ? nullptr : &m_playlistContent)`로 호출.
  - **빌드 함정**: C2572 — 헤더와 .cpp 정의 양쪽에 `= nullptr` 기본값을 쓰면 "기본 인수 재정의" 오류. 기본값은 헤더에만 두고 .cpp 정의에서는 뺄 것.
- **버전**: 앱 1.8.14 → 1.8.15, 확장 1.7.9 → 1.7.10 (background.js만 변경, content.js 동일). node --check 통과. MSBuild 오류 0/경고 0. Setup `EasyDownload_v1.8.15_Setup.exe` 27,641,533 bytes + zip 27,393,592 bytes (구 v1.8.13 삭제, v1.8.14 Setup은 만든 적 없음).
- **남은 불확실성 (중요)**: 매니페스트 읽기는 해결했지만, **세그먼트(.ts)도 엣지에서 403이 날 수 있음**. 세그먼트는 앱(WinHTTP)이 직접 받는데, 매니페스트와 같은 보호가 걸려 있으면 세그먼트도 403 → 다운로드 실패. 세그먼트가 다른 호스트/느슨한 보호면 됨. 테스트에서 세그먼트 403이 확인되면 다음 단계는 확장 프로그램이 세그먼트까지 브라우저에서 받아 앱에 넘기는 방식.
- **PENDING USER TEST**: v1.8.15 설치 → **새 탭에서 javideo Play → 다운로드** (토큰은 새로 감지한 영상으로). 매니페스트는 앱이 안 가져오고 확장이 가져오므로, 다운로드가 시작되는지/끝까지 가는지 확인. 실패하면 `%TEMP%\easydownload-debug.log`의 `DownloadBuffer status=` (세그먼트 403 여부) 확인.

## v1.8.15 실패 분석 (2026-12-03) — 백그라운드 fetch는 cross-site라 403
- **증상**: v1.8.15(앱 1.8.15.0 + 확장 1.7.10) 설치 확인됨. 그런데 다운로드가 yt-dlp로 가서 `[generic] ... 403` 오류 (스크린샷, 상태: 오류, 크기 0 B). debug log 12:32:23/12:32:32에 `yt-dlp cmd=` 두 번 찍힘 → playlistContent가 비어서 yt-dlp 경로로 간 것.
- **원인**: 1.7.10의 downloadVideo fetch는 **백그라운드 서비스 워커**에서 실행됨. referer가 javideo.net(메인 페이지)이고 대상이 play.javideo.net이라 Sec-Fetch-Site가 cross-site → 엣지가 403. 임베드 페이지 안의 fetch(hls.js, same-origin)만 됨. 즉 백그라운드 fetch는 yt-dlp/curl과 똑같이 막힘. 1.7.10 방식은 원리적으로 안 되는 설계였음.
- **교훈**: 매니페스트 fetch는 반드시 **콘텐츠 스크립트(임베드 페이지 안, same-origin)** 에서 해야 함. 백그라운드 워커 fetch는 cross-site라 안 됨.

## v1.8.16 (2026-12-03) — 매니페스트를 임베드 페이지 안에서 가져오기 (확장 1.7.11)
- **방식**: content.js의 `checkPerfHls()` / `checkHlsJsVideo()`를 async로 바꿔, 매니페스트 URL을 감지하면 그 자리(임베드 페이지, same-origin)에서 `fetch(url, {credentials: "same-origin"})`로 텍스트를 읽어 `videoDetected` 메시지의 stream에 `playlistContent`로 함께 보냄. background.js는 videoDetected 저장 시 playlistContent를 보존(기존 항목 업데이트 경로에도 추가)하고, downloadVideo/툴바 클릭 시 tabVideos에서 저장된 playlistContent를 우선 사용. 백그라운드 fetch는 폴백으로만 남김.
- **앱 변경 없음** (1.8.15의 playlistContent 경로 그대로 사용). 버전만 1.8.15 → 1.8.16으로 올려서 Setup으로 새 확장을 배포.
- **버전**: 앱 1.8.15 → 1.8.16, 확장 1.7.10 → 1.7.11 (content.js + background.js 변경). node --check 통과. MSBuild 오류 0/경고 0. Setup `EasyDownload_v1.8.16_Setup.exe` 27,635,636 bytes + zip 27,386,000 bytes (구 v1.8.15 삭제).
- **주의 — 확장 프로그램 다시 로드 필수**: Setup으로 확장 파일만 바꿔서는 크롬이 새 코드를 안 읽음. 반드시 **chrome://extensions에서 EasyDownload 새로고침(리로드)** 하거나 크롬을 재시작한 뒤 테스트할 것. 안 그러면 1.7.10 코드가 메모리에 남아서 똑같이 실패함.
- **남은 불확실성**: 매니페스트 읽기는 해결(예상)했지만, **세그먼트(.ts)도 엣지에서 403이 날 수 있음**. 세그먼트는 앱(WinHTTP)이 직접 받음. 세그먼트 403이면 다음 단계는 확장이 세그먼트까지 브라우저에서 받아 앱에 넘기는 방식.
- **PENDING USER TEST**: v1.8.16 설치 → **chrome://extensions에서 EasyDownload 리로드** → 새 탭에서 javideo Play → 다운로드 → 끝까지 가는지 확인. 실패하면 `%TEMP%\easydownload-debug.log`의 `DownloadBuffer status=` (세그먼트 403 여부) 확인.

## v1.8.16 실패 분석 (2026-12-03) — 매니페스트는 마스터, 상대 URL 기준이 엣지
- **증상**: v1.8.16 설치 + 확장 리로드 후 다운로드. 이번엔 yt-dlp가 아니라 네이티브 HLS로 감 (오류 메시지 "HLS 스트림 다운로드 실패 (세그먼트 수신 차단 또는 재생 목록..."). 즉 playlistContent 전달은 성공. 그런데 크기 0 B, 오류.
- **로그**: 12:39 `DownloadBuffer status=404 url=https://play.javideo.net/v/1080p/video.sb` (두 번). 앱이 세그먼트/변형 URL을 `https://play.javideo.net/v/1080p/video.sb`로 만들어서 404.
- **원인**: 매니페스트는 **마스터 플레이리스트**이고 변형 URL이 상대 경로(`1080p/video.sb`). 이 상대 URL의 기준은 `/v/{token}`이 아니라 **엣지 URL**(302 리다이렉트 목적지, `o-lvuv4rkrnx.vid-snap-player.com/o/{expiry}/{sig}/202610/{uuid}/playlist.sb`가 있는 디렉토리). 앱은 playlistUrl=`/v/{token}`을 기준으로 ResolveUrl해서 틀린 URL을 만듦.
- **교훈**: 상대 URL은 매니페스트가 실제로 받아진 최종 URL(리다이렉트 후)을 기준으로 해석해야 함. pre-fetched content를 쓸 때는 최종 URL도 함께 전달해야 함.

## v1.8.17 (2026-12-03) — 미디어 플레이리스트까지 임베드 페이지에서 해결 + 기준 URL 전달 (확장 1.7.12)
- **방식**: content.js에 `fetchMediaPlaylist(url)` 추가. 매니페스트를 임베드 페이지에서 fetch하고, 마스터면 BANDWIDTH가 가장 큰 변형을 따라가서 **미디어 플레이리스트** 텍스트 + 그 최종 URL(엣지 기준 URL)을 반환. `videoDetected`의 stream에 `playlistContent`(미디어 플레이리스트 텍스트) + `playlistBaseUrl`(최종 URL)을 함께 보냄. background.js는 둘 다 저장/전달. 앱은 `playlistBaseUrl`을 `DownloadHlsStream`의 기준 URL로 사용 (세그먼트 ResolveUrl 기준). 앱 변경: `VideoDetectedInfo.playlistBaseUrl`, `DownloadTask.m_playlistBaseUrl`, `AddTask` 파라미터, MainWindow 전달, WorkerLoop에서 `hlsBaseUrl = playlistBaseUrl ? playlistBaseUrl : m_url`.
- **버전**: 앱 1.8.16 → 1.8.17, 확장 1.7.11 → 1.7.12 (content.js + background.js 변경). node --check 통과. MSBuild 오류 0, 경고 1 (기존 EmbeddedBrowser.cpp C4129 — 이번 변경과 무관). Setup `EasyDownload_v1.8.17_Setup.exe` 27,649,228 bytes + zip 27,402,072 bytes (구 v1.8.16 삭제).
- **주의 — 확장 프로그램 다시 로드 필수**: chrome://extensions에서 EasyDownload 리로드 (또는 크롬 재시작) 후 테스트할 것.
- **남은 불확실성**: 세그먼트(.ts) 자체가 엣지에서 403이 날 수 있음. 세그먼트는 앱(WinHTTP)이 직접 받음. 세그먼트 403이면 다음 단계는 확장이 세그먼트까지 브라우저에서 받아 앱에 넘기는 방식 (또는 세그먼트 URL이 엣지 서명 경로라서 WinHTTP로도 될 수 있음 — 테스트로 확인).
- **PENDING USER TEST**: v1.8.17 설치 → 확장 리로드 → 새 탭 javideo Play → 다운로드 → 끝까지 가는지 확인. 실패하면 `%TEMP%\easydownload-debug.log`의 `DownloadBuffer status=` 확인 (세그먼트 URL이 엣지 기준인지, 403인지).

## v1.8.17 실패 분석 (2026-12-03) — 세그먼트가 엣지에서 403
- **증상**: v1.8.17 설치 + 확장 리로드 후 다운로드 시작은 되는데 0 B, 0 KB/s에서 멈춤. 상태 "다운로드 중", 분할 연결 8개. 진행 안 됨.
- **로그**: 세그먼트 URL은 이제 엣지 기준으로 올바르게 만들어짐 (`o-lvuv4rkrnx.vid-snap-player.com/o/{expiry}/{sig}/202610/{uuid}/1080p/video{N}.png`). 그런데 전부 `DownloadBuffer status=403` (재시도해도 계속 403). 세그먼트는 `.ts`가 아니라 `.png` 이름 (fMP4/CMAF 조각을 .png로 위장).
- **원인 확인**: curl(브라우저 헤더+Referer)도 403, yt-dlp --impersonate chrome도 403 (세그먼트 URL 직접 테스트, 2026-12-03 12:53). 즉 **매니페스트뿐 아니라 세그먼트도 브라우저가 아닌 클라이언트는 전부 막힘**. TLS 지문 문제가 아님 (impersonation도 실패) — 임베드 페이지 안에서의 fetch 문맥(Sec-Fetch 등)이 필요함.
- **교훈**: 엣지는 매니페스트와 세그먼트 모두 "임베드 페이지 안에서 fetch한 것"만 허용. 앱(WinHTTP)이 직접 받는 건 원천적으로 안 됨. 세그먼트까지 브라우저가 받아서 앱에 넘겨줘야 함.

## v1.8.18 (2026-12-03) — 세그먼트를 브라우저(콘텐츠 스크립트)가 받아 앱에 전달 (확장 1.7.13)
- **방식**: `HlsSegmentBridge` (HlsDownloader.h/.cpp) — LocalServer `POST /hls-segment`가 세그먼트 바이트를 받아 저장하고, HLS 다운로더는 조건 변수로 기다림. `DownloadHlsStream`에 `SegmentProviderCallback` 파라미터 추가; provider가 설정되면 `DownloadSegment`가 DownloadBuffer 대신 bridge에서 기다림 (120초 타임아웃, 최대 5회 재시도). DownloadTask는 javideo HLS + playlistContent 있을 때만 provider를 넘김 (다른 사이트는 기존 DownloadBuffer 유지).
- **확장**: content.js `fetchSegmentsToApp()` — 다운로드 클릭 시 background.js가 `fetchSegments` 메시지를 보내면, 임베드 iframe(`play.javideo.net`에서만 동작)이 미디어 플레이리스트를 파싱해 세그먼트 URL을 구하고, 각 세그먼트를 `fetch(credentials: "include")`로 받아 `POST http://127.0.0.1:18989/hls-segment` (헤더 `X-Video-Url`, `X-Segment-Index`, 본문은 바이너리 ArrayBuffer, 동시 4개)로 앱에 넘김. background.js `downloadVideo`는 `/video` POST 후 해당 비디오가 있는 탭(`tabVideos.entries()`에서 찾은 videoTabId)에 `fetchSegments` 메시지를 보냄. LocalServer CORS 허용 헤더에 `X-Video-Url, X-Segment-Index` 추가 (preflight용).
- **버전**: 앱 1.8.17 → 1.8.18, 확장 1.7.12 → 1.7.13. node --check 통과. MSBuild 오류 0, 경고 0. Setup `EasyDownload_v1.8.18_Setup.exe` 27,787,376 bytes + zip 27,538,467 bytes (구 v1.8.17 삭제).
- **주의 — 확장 프로그램 다시 로드 필수**: chrome://extensions에서 EasyDownload 리로드 (또는 크롬 재시작) 후 테스트할 것.
- **남은 불확실성**: (1) 콘텐츠 스크립트에서 `http://127.0.0.1:18989`로 POST가 mixed-content/CORS preflight에서 막히지 않는지 (localhost는 secure context라 될 것으로 예상, LocalServer OPTIONS 처리 있음). (2) 세그먼트 fetch가 hls.js와 같은 CORS 조건에서 되는지 (비디오가 재생되므로 될 것으로 예상). (3) 세그먼트 수가 ~700개라 전체 완료까지 몇 분 걸릴 수 있음 (동시 4개).
- **PENDING USER TEST**: v1.8.18 설치 → 확장 리로드 → 새 탭 javideo Play → 다운로드 → 진행률이 오르고 파일이 완성되는지 확인. 실패하면 `%TEMP%\easydownload-debug.log` 확인 (이번엔 DownloadBuffer 403이 아니라 bridge 대기 타임아웃 패턴).

## v1.8.18 실패 + javideo 작업 일시 중단 (2026-12-03)
- **v1.8.18 테스트 실패**: 사용자가 "안되" 보고 (12:58 KST). 세그먼트 브라우저 전달 방식도 안 됨. 구체적인 실패 원인(로그/스크린샷)은 이번에 확인 안 됨.
- **사용자 결정**: "일단 포기하자" — javideo 작업 일시 중단. 나중에 다시 할 수 있음. v1.8.18 Setup은 프로젝트 폴더에 남아 있음 (EasyDownload_v1.8.18_Setup.exe 27,787,376 bytes + zip).
- **다음에 다시 할 때 확인해야 할 것**: 세그먼트가 앱에 실제로 도착했는지 (LocalServer /hls-segment 도착 여부를 확인할 로그가 없음 — 디버그 로그에 기록 추가 필요), 콘텐츠 스크립트→127.0.0.1 POST가 CORS/mixed-content에서 막혔는지, fetchSegments 메시지가 임베드 iframe에 도달했는지, HlsSegmentBridge 대기가 타임아웃됐는지.

---

### 🌐 v1.8.21 (2026-12-11) — 교차 출처 임베드 iframe `Referer` 누락(403) 해결 및 `123av.com` 지원 (확장 1.7.13)
- **실제 문제/원인**:
  - `123av.com`은 영상 플레이어를 교차 출처 iframe(`sadie-shop.site/e/...`)에 임베드하며, iframe 내부 `<meta name="referrer" content="origin-when-cross-origin">` 정책에 의해 CDN(`freeboldspirit.site` / `freeboldpath.site`) `.m3u8` 및 TS 세그먼트(`.css`/`.svg`/`.webp` 위장) 요청 시 `Referer: https://sadie-shop.site/`를 전송함.
  - Cloudflare CDN이 상위 페이지 주소(`Referer: https://123av.com/...`) 또는 빈 `Referer` 요청에 대해 **HTTP 403 Forbidden**으로 즉시 차단함 (`%TEMP%\easydownload-debug.log`에서 `DownloadBuffer status=403` 확인).
  - 크롬 확장 `background.js`(`onResponseStarted`)가 `details.initiator`나 실제 요청 `Referer` 대신 `tab.url`(`https://123av.com/...`)을 `referer`로 저장하고 `parseM3u8Variants`를 호출하여 화질 파싱과 데스크톱 다운로드 모두 403 실패함. 또한 `popup.js`와 `chrome.action.onClicked`도 `v.referer` 대신 `tab.url`을 덮어쓰고 있었음.
- **방지 원칙 (Cross-Origin Embed Referer Preservation)**:
  1. **실제 요청 `Referer` 및 `details.initiator` 우선 보존**: `chrome.webRequest.onSendHeaders` (`["requestHeaders", "extraHeaders"]`)로 실제 전송된 `Referer` 헤더를 추적하고, 미캡처 시 `details.frameId !== 0 && details.initiator` 출처(`https://<embed-origin>/`)를 최우선 `referer`로 사용하여 `tab.url` 덮어쓰기를 원천 차단할 것.
  2. **팝업/툴바/콘텐츠 전 구간 `v.referer` 계승**: `popup.js` 및 `chrome.action.onClicked`에서 `v.referer || tab.url` 순서를 준수하여 감지된 iframe 출처 Referer가 전송 직전 유실되지 않도록 할 것.
  3. **직접 URL 추출 Fallback (`Jav123Extractor`)**: `123av.com/me/ws` 페이지 URL 직접 입력 시에도 임베드 iframe URL 추출 → `/stream?id=...` JSON API 호출 → `.m3u8` 및 임베드 origin `Referer` 조합으로 즉시 HLS 다운로드가 동작하도록 유지할 것.

---

### 🌐 v1.8.22 (2026-12-11) — `javideo.net` 브라우저 세그먼트 브리지(`HlsSegmentBridge`) 복구 및 릴레이/순차 소비 전환 (확장 1.7.14)
- **실제 문제/실수**:
  - `javideo.net`은 `play.javideo.net/v/{token}` 및 엣지(`vid-snap-player.com`)가 브라우저 임베드 iframe 컨텍스트 외의 요청(`curl`, `yt-dlp`, WinHTTP, 백그라운드 `fetch`)을 전부 403으로 차단함.
  - 기존 구현(v1.8.18)이 동작하지 않았던 5가지 결함 발견:
    1. `extension/background.js`의 `downloadVideo`가 `tabVideos.values()`로 순회하여 `videoTabId`가 미선언(`ReferenceError`) 상태였으며, 이로 인해 `fetchSegments` 메시지가 단 한 번도 전송되지 않음.
    2. `extension/content.js`의 `fetchSegmentsToApp` 및 `chrome.runtime.onMessage` 리스너가 `if (isIframe) { ... return; }` 블록 바깥(최상위 창 영역)에 배치되어, 정작 `play.javideo.net` iframe은 리스너 등록 전에 `return`해 버리고 최상위 창은 `hostname !== "play.javideo.net"` 가드에 걸려 즉시 반환하는 데드 코드였음.
    3. `https://play.javideo.net` 페이지 컨텍스트에서 `http://127.0.0.1:18989/hls-segment`를 직접 `fetch`하여 Chrome의 Mixed Content / Private Network Access(PNA) 차단 대상이 되었음(`LocalServer.cpp`에도 `Access-Control-Allow-Private-Network: true` 누락).
    4. 브라우저는 세그먼트를 `0, 1, 2, ...` 순차로 전송하는 반면, C++ `DownloadHlsStream`은 8개 슬라이스(`0..N/8`, ..., `7N/8..N`)를 동시에 대기시켜 2시간 영상의 뒷부분 워커가 120s 타임아웃에 걸릴 위험이 있었음.
    5. `HlsSegmentBridge` 대기 실패 시 Phase 2 재시도 큐가 이미 소비/제거된 세그먼트를 대상으로 `5 * 8`회 대기하며 수십 분간 정체될 수 있었음.
- **방지 원칙**:
  1. **iframe 전용 작업은 반드시 `if (isIframe)` 블록 내부에서 리스너/로직을 완결**하고, 최상위 창 코드와 분리하여 조기 `return`으로 누락되지 않게 할 것.
  2. **HTTPS 페이지 → `http://127.0.0.1` 직접 `fetch` 금지(확장 릴레이 원칙)**: 콘텐츠 스크립트는 세그먼트 수신(`credentials: "include"`)만 수행하고, 바이트 전달은 `chrome.runtime.sendMessage("relayHlsSegment")`를 통해 **확장 백그라운드 서비스 워커가 `127.0.0.1`로 POST** 하도록 하여 Mixed Content/PNA 정책을 원천 회피할 것(`LocalServer`에도 `Access-Control-Allow-Private-Network: true` 병행 명시).
  3. **브리지 소비자 순차 소비(`workersCount = 1`) & 중복 재시도 차단**: 브라우저가 `0, 1, 2, ...` 순서로 밀어넣는 브리지 모드에서는 C++ 소비자도 1워커 순차 소비 + 단일 깔끔 대기(`WaitForSegment`) + 종료/중단 시 `ClearVideo` 정리 및 `pauseFlag` 조기 깨우기로 타임아웃과 행(hang)을 원천 방지할 것.

---

### 🌐 v1.8.23 (2026-12-11) — 교차 출처 CDN `Access-Control-Allow-Origin: *` CORS `credentials: "include"` 차단 수정 및 브리지 진단 로그 추가 (확장 1.7.15)
- **실제 문제/실수**:
  - `v1.8.22` 설치 후 실제 테스트 시 `.hls_parts` 폴더까지는 생성되었으나(즉 `playlistContent` 전달 및 `DownloadHlsStream` 진입은 성공), 세그먼트 파일이 0개로 멈춤.
  - 원인: `fetchMediaPlaylist()`는 `{ credentials: "same-origin" }`을 사용해 성공했으나, `fetchSegmentsInIframe()`은 교차 출처 CDN(`vid-snap-player.com`) 세그먼트 요청에 `{ credentials: "include" }`를 지정함.
  - 스트리밍 CDN이 `Access-Control-Allow-Origin: *`를 반환하는 경우 Fetch/CORS 규격상 `credentials: "include"`는 무조건 `TypeError: Failed to fetch`로 거부되며, 기존 `catch (e) {}` 블록이 예외를 삼켜 0바이트 정지 상태가 발생함.
- **방지 원칙**:
  1. **브라우저 내 HLS 세그먼트 `fetch`는 `credentials: "same-origin"` 기본 사용**: `hls.js` 기본 동작(`withCredentials = false`)과 동일하게 `same-origin`을 기본으로 사용하여 와일드카드 CORS(`*`)와 충돌하지 않게 하고, `401`/`403` 응답 시에만 `"include"`로 폴백 재시도할 것.
  2. **브리지 실패 삼킴(`catch {}`) 금지 및 `/bridge-log` 기록**: iframe 세그먼트 fetch 실패, `background.js` 중계 실패, `/hls-segment` 초기 도착 여부를 `%TEMP%\easydownload-debug.log`에 기록하여 즉시 원인을 추적할 수 있도록 유지할 것.

---

### 🧩 v1.8.24 (2026-12-11) — HLS 영구 404 세그먼트 허용 병합(90%+) 및 재시작 시 가짜 `"완료"` ETA 표시 수정
- **실제 문제/실수**:
  1. 일부 HLS 스트리밍 CDN에서 극소수 세그먼트가 영구적으로 `HTTP 404/410`을 반환하는 경우, 기존 `HlsDownloader`는 `404` 세그먼트도 일반 일시 오류와 동일하게 13회(`5` + `8` 백오프) 재시도한 뒤 `completedCount < totalSegments` 조건에 걸려 전체 병합을 포기하고 `false`를 반환함. 결과적으로 99% 이상 받아진 `.hls_parts` 캐시 폴더만 남고 최종 `.mp4` 파일이 생성되지 않으며, 재시작을 눌러도 영구 404 세그먼트 때문에 무한 실패가 반복됨.
  2. `DownloadTask::WorkerLoop`가 `HlsDownloader::DownloadHlsStream` 호출 직전에 `m_speedTracker.Update(0)`을 선행 호출하여 `m_samples`에 `0` 기준점이 찍힌 상태에서, 재시작 시 이미 디스크에 존재하는 `.hls_parts` 크기(`preBytes`)가 즉시 누적 보고되어 `SpeedTracker`가 초당 수 GB/s의 가짜 속도를 산출함. 이로 인해 `GetRemainingSeconds()`가 `0`을 반환하고, `FormatEta(0)`이 `L"완료"` 문자열을 반환하여 진행률이 99.3%인 상태에서도 남은 시간(ETA) 컬럼에 `"완료"`가 표시되는 착시 결함이 발생함.
- **방지 원칙**:
  1. **영구 결손(`HTTP 404/410`) 세그먼트 빠른 판별 및 부분 병합 허용**: `404/410` 응답은 1회(300ms)만 재확인 후 즉시 `permanentlyMissing`으로 분류해 Phase 2 백오프 재시도를 건너뛰며, 중단/일시정지 없이 완료율 90% 이상(`doneCount * 100 >= totalSegments * 90`)이고 `doneCount + missCount >= totalSegments`이면 누락 세그먼트만 건너뛰고 정상 세그먼트를 `.mp4`로 병합 완료할 것.
  2. **재시작(`Resume`) 캐시 바이트의 `SpeedTracker` 오염 차단 및 `FormatEta(0)` 문구 분리**: `DownloadHlsStream` 진입 전 `m_speedTracker.Update(0)`을 호출하지 말 것(첫 실제 네트워크 진행 시 `SpeedTracker`가 자연 초기화됨). 또한 `FormatEta(0)`은 완료 상태 문구(`L"완료"`) 대신 `L"1초 미만"`을 반환하도록 유지하여 진행 중 `"완료"` 오인을 방지할 것.

---

### 🌐 v1.8.25 (2026-12-15) — PikPak(`mypikpak.com`) 확장자 없는/래핑 스트림(`ts_downloader`, `dl-*.mypikpak.com/download/`) 감지 및 전체화면/모달 플로팅 버튼 개선 (확장 1.7.16)
- **실제 문제/실수**:
  1. **클라우드 드라이브형 확장자 없는 스트림 및 래핑 URL 미감지**: PikPak 원본 화질(`dl-*.mypikpak.com/download/?...&category=original`)에는 `.mp4`/`.m3u8` 확장자나 `video`/`stream`/`play` 키워드가 없고, 1080P/720P 화질은 `<video src="blob:...">` + `web-vod-xdrive.mypikpak.com/ts_downloader?...&url=<인코딩된_MP4>` + Byte-Range `206` 요청으로 재생됨. 기존 `background.js` 스니퍼는 확장자/키워드와 `Content-Length > 500KB`에만 의존해(`Content-Range` 미확인) 이를 전혀 감지하지 못함.
  2. **최상위 창 `<video>` 보고 누락 및 `blob:` 폴백 버그**: `content.js` 최상위 창에는 `iframe`용 `notifyMedia`가 빠져 있어 `<video>` 직접 `src`를 백그라운드에 보고하지 못했고, 스트림 미감지 시 `v.currentSrc || v.src` 폴백이 `blob:` URL을 그대로 노출함.
  3. **전체 뷰포트 모달/전체화면에서의 버튼 가림 및 헤더 충돌**: `div.file-manager-container.dark`처럼 뷰포트 상단에 딱 붙은 플레이어에서는 `top = 4px, left = right - 36px`가 상단 닫기(`X`) 버튼·헤더 영역과 겹치며, `document.body`에만 버튼을 붙여 `fullscreenElement` 진입 시 사라짐.
- **방지 원칙**:
  1. **래핑 URL 언래핑 + `Content-Range` 총 크기 기반 스니핑**: `background.js`에서 `ts_downloader?url=` 파라미터를 디코딩해 실제 스트림 URL을 추출하고, `206 Partial Content` 응답 시 `Content-Range`의 전체 크기를 함께 판별하여 소용량 초기 프로브 누락을 방지할 것.
  2. **최상위 창 `<video>`/`<audio>` `videoDetected` 보고 및 `blob:` 폴백 배제**: 최상위 창에서도 유효한 `http(s)://` 미디어 소스를 `videoDetected`로 보고하되, `blob:`/`data:` URL은 다운로드 폴백에 절대 넣지 않고 `performance.getEntriesByType("resource")`로 실제 스트림을 복원할 것.
  3. **`fullscreenElement` 대응 및 모달 헤더 안전 배치**: UI 호스트를 `document.fullscreenElement || document.body`로 동기화하고, 뷰포트 대부분을 덮는 모달 플레이어(`rect.top < 38`)에서는 상단 헤더/닫기 버튼을 피해 안전한 위치에 가시적으로 배치할 것.

---

### 🔄 v1.8.26 (2026-12-15) — 회전 서명 URL(PikPak) 재다운로드 시 기존 미완성 `.egpart` 구간 자동 이어받기 및 청크 재시도·동시 연결 안정화
- **실제 문제/실수**:
  1. `WM_EXT_VIDEO` 경로에 기존 미완성 작업 매칭이 전혀 없었고, `WM_EXT_DOWNLOAD`도 정확한 URL 일치만 확인하여, 매 방문/재생마다 `dl-*` 호스트·`fid`·`expire`·`sign`이 새로 발급되는 PikPak에서 다시 다운로드를 누르면 기존 미완성 작업(`Error`/`Paused`)과 연결되지 않고 `파일명 (1).mp4`로 0%부터 새로 받아짐.
  2. `DownloadTask::WorkerThreadFunc`에서 `DownloadRange`가 일부 바이트를 수신한 뒤 연결이 끊어져도 `retryCount`가 `0`으로 리셋되지 않아 대용량 전송 중 누적 5회 끊김만으로 전체 워커가 종료되었고, `m_serverLimitHit`도 재시작(`WorkerLoop`) 시 리셋되지 않았음. 또한 `.egpart` 이어받기 시 이미 완료된 청크 외의 남은 미수신 구간이 워커 수보다 적을 때 분할 가속되지 못했음.
- **방지 원칙**:
  1. **안정 식별자(`fileid+category`) 및 `.egpart` 크기 호환 기반 자동 이어받기**: `DownloadManager::FindResumableTask`에서 `Paused`/`Error` 상태의 기존 작업을 PikPak `(fileid, category)`·대상 경로(`.egpart` + `TOTAL_BYTES` 일치)·URL 순으로 조회해 `MainWindow`(`WM_EXT_DOWNLOAD`, `WM_EXT_VIDEO`)에서 새 서명 URL/쿠키/Referer로 갱신 후 즉시 `Resume()`할 것(품질 불일치 `.egpart` 덮어쓰기 방지 포함).
  2. **진전 시 `retryCount` 리셋 및 PikPak CDN 동시 연결 상한(최대 4)**: `DownloadRange` 시도에서 `bytesRead > 0` 진전이 있으면 `retryCount = 0`으로 초기화하고, `WorkerLoop` 진입 시 `m_serverLimitHit`를 초기화하며, `dl-*.mypikpak.com/download/` 호스트는 동시 연결을 최대 4개로 제한하고 이어받기 시 미수신 구간을 우선 정렬·분할할 것.

---

### 🔗 v1.8.27 (2026-12-15) — 다운로드 웹페이지 주소(`m_pageUrl`) 영구 보관 및 복사 UI 지원 (확장 1.7.17)
- **실제 문제/실수**:
  1. `WM_EXT_VIDEO`가 `AddTask` 호출 시 `originalUrl`/`pageUrl`을 비운 채 전달해 실제 영상을 눌렀던 웹페이지 주소(`info->pageUrl`)가 저장되지 않았고, `DownloadManager::SaveTasks()`(`tasks.dat`)도 `m_url` / `m_originalUrl` 구분 없이 4줄만 저장해 재시작 후 원 웹페이지 주소가 유실됨. 또한 `/download` 가로채기 및 컨텍스트 메뉴에서도 활성 탭의 `pageUrl`을 보내지 않았음.
  2. `MainWindow` 우클릭 메뉴(`다운로드 주소 복사`)와 `DownloadInfoDialog`/`DownloadProgressDialog` 모두 CDN/스트림 직링크만 표시·복사할 수 있어, 만료되거나 중단된 작업을 다시 받기 위해 원래 웹페이지로 돌아갈 주소를 복사하기 어려웠음.
- **방지 원칙**:
  1. **직링크(`m_url`), 재추출 원본(`m_originalUrl`), 웹페이지(`m_pageUrl`) 3종 분리 보관**: `m_pageUrl`을 전용 필드로 분리해 `LinkExtractor` 경로(`m_originalUrl != m_url`)와 충돌하지 않게 유지하고, `TASKS_V2`(`tasks.dat` 하위 호환) 및 `EGPART_V2`(`PAGE_URL:`)에 모두 영속 저장할 것.
  2. **UI 전 경로(메인 목록·우클릭 메뉴·진행/상세 창)에서 웹페이지 주소 노출 및 복사 제공**: 메인 목록 `웹페이지` 열, 우클릭 `웹페이지 주소 복사(&G)`, 진행 창·상세 정보 창의 별도 복사 버튼을 통해 언제든 원 웹페이지 주소를 복사하거나 브라우저로 열 수 있도록 유지할 것.

---

### 🎬 v1.8.28 (2026-12-15) — 미완성/중단 영상의 연속 수신 앞부분만 재생 가능한 MP4로 추출 (`「받은 부분만 영상 저장」`)
- **배경 및 확인 사실**:
  - PikPak 비로그인 공유 링크(`/s/...`) 등은 서버(`X-Xos-Err-Desc: 10`)가 파일 앞 ~55% 구간까지만 `206` 전송하고 이후 구간을 `HTTP 416`으로 차단함.
  - 사전 할당(`Sparse`) 파일과 `.egpart` 청크 기록에서 `0`바이트부터 연속 수신된 앞부분(`prefixBytes`)은 `moov`가 앞에 있는 MP4 또는 MPEG-TS(`transcoded`)인 경우 앞부분 재생이 가능함.
  - 단, `ffmpeg`로 앞부분을 자를 때 끝 패킷이 절단되어 `Packet corrupt` 경고가 나므로 `-fflags +discardcorrupt -err_detect ignore_err` 옵션이 없으면 종료 코드 `1`로 실패 판정됨.
- **구현/방지 원칙**:
  1. **`.egpart` 기반 연속 앞부분(`GetContiguousDownloadedPrefix`) 정확 산출 및 원본 보존**: `m_chunks` 또는 `.egpart` 구간을 `startByte` 순 정렬해 첫 공백 이전 연속 바이트(`prefixBytes`)만 계산하고, 원본 파일·`.egpart`는 절대 수정하지 않고 별도 `*_partial.mp4`로 저장할 것.
  2. **`ffmpeg` `subfile` + `+discardcorrupt` 무손실 추출**: 디스크 복제 없이 `subfile,,start,0,end,<prefixBytes>,,:<srcPath>`와 `-fflags +discardcorrupt -err_detect ignore_err -c copy -movflags +faststart`로 깔끔히 추출하며, `moov atom not found` 실패 시 원인을 명확히 안내할 것.

---

### 📂 v1.8.29 (2026-12-15) — PikPak 내 드라이브 저장 후 파일명 누락(`Recently Saved _ PikPak Cloud`) 수정 및 `g=` 콘텐츠 해시 기반 이어받기 (확장 1.7.18)
- **실제 문제/실수**:
  1. PikPak에서 스트림 요청이 모달 DOM(`div.header > span.title`) 렌더링보다 먼저 감지되면 `background.js`가 탭 제목 `"Recently Saved | PikPak Cloud"`(`PikPak Cloud` 접미사 미제거)를 먼저 등록했고, 뒤이어 `content.js`가 모달의 실제 파일명을 `preferTitle: true`로 보내도 `addStream()`이 기존 `detectedStreams[idx].title`을 덮어쓰지 않았으며 `reportedTopMediaUrls` 시그니처에 `modalTitle`이 빠져 재전송도 차단됨.
  2. 공유 링크(`/s/...`) 파일을 `내 픽팍에 저장`해 `/drive/...`로 옮기면 `fileid`가 새로 발급되는데, 기존 `ExtractPikPakIdentity`가 `fileid`만 비교해 동일 파일(`g=` gcid 콘텐츠 해시 및 `f=` 크기 일치)인데도 `(1)` 새 작업으로 생성됨.
- **방지 원칙**:
  1. **`addStream()` / `videoDetected`의 `preferTitle` 우선 갱신 및 DOM `span.title` 직접 추출**: `.file-manager-container > .header > .title`을 직접 읽고(`pikpak` 문자열 배제 금지), `reportedTopMediaUrls` 키에 `title`을 포함하며 `preferTitle` 또는 비제네릭 제목 수신 시 캐시와 드롭다운/다운로드 제목을 즉시 최신화할 것.
  2. **PikPak `g=` (`gcid`) 콘텐츠 해시 기반 이어받기 매칭**: `ExtractPikPakIdentity`에서 `fileid`뿐 아니라 `g=` 파라미터를 함께 추출해 `(sameFileId || sameGcid) && sameCategory && sameSize` 조건으로 공유 링크 → 내 드라이브 간 이어받기도 자동 연결할 것.




### 🎬 확장 1.7.19 (2026-12-18, 앱 1.8.29 유지) — javmit.com 등 `data-default-src` 지연 로드 플레이어 감지
- **실제 문제**: javmit.com(rawx-player + hls.js + Plyr)은 재생 전 `<video>`에 `src`가 없고 실제 매니페스트가 `data-default-src="https://s5.javmit.com/<품번>/master.m3u8"`에만 있으며, 화질 버튼이 `data-src`+`data-label`(AUTO/1080P/480P), `og:video` 메타도 master를 가리킴. 기존 감지는 `currentSrc/src`(빈 값/`blob:`)와 webRequest 스니핑(재생+광고 후에만 매니페스트 요청)뿐이라 재생 전에는 다운로드 주소를 전혀 못 가져옴. CDN은 Referer 없으면 매니페스트·세그먼트 모두 403, 페이지 Referer면 200 (실측).
- **방지 원칙**: `content.js` 최상위/iframe 모두 `currentSrc`가 http가 아니면 `data-default-src`/`data-src`로 폴백하고, 최상위에서는 화질 버튼 등 DOM에 선언된 미디어 URL(`.m3u8/.mpd/.mp4/.webm/.m4v`만, 이미지 lazy-load `data-src` 제외)과 `og:video`를 재생 전에 `videoDetected`로 보고할 것. Referer는 페이지 URL로 전달해 앱 `HlsDownloader`가 master→최고 화질 variant와 세그먼트에 그대로 쓰게 할 것. 확장만 변경 시 manifest 버전 상향 + 3곳(소스/bin\Release/설치 위치) 동기화 + findstr 확인, 사용자는 chrome://extensions 새로고침 필요.

### 🎬 확장 1.7.20 (2026-12-18, 앱 1.8.29 유지) — 페이지 위 플로팅 버튼 캡처 위임 + 자막 트랙 다운로드
- **실제 문제 1**: javmit.com에서 확장 팝업 메뉴로는 다운로드가 되는데 페이지 영상 위 플로팅 버튼이 동작하지 않음. 사이트가 플레이어에 캡처 단계 클릭 핸들러(팝언더 광고)를 걸어 두는 등, 버튼의 일반 `onclick`까지 클릭이 도달하지 못하는 환경이 있음.
- **방지 원칙 1**: 우리 UI(플로팅 버튼/드롭다운 닫기/다운로드 버튼/카드) 클릭은 `window` 캡처 단계 위임으로 가장 먼저 처리하고 `stopImmediatePropagation`으로 사이트 핸들러(팝언더 포함)에 넘기지 말 것. 스트림 객체는 요소의 `__easydlStream` 등에 보관해 위임 핸들러가 사용.
- **실제 문제 2**: javmit은 `<track kind="subtitles" srclang="ko" src="https://s5.javmit.com/<품번>/subs/ko.vtt">` 등 13개 언어 자막을 제공하는데 받을 방법이 없었음 (ko.vtt 실측 200, 28KB, Referer 없이도 됨).
- **방지 원칙 2**: `video track[kind=subtitles/captions]`를 스캔해 자막 항목으로 보고할 것 (한국어/페이지 언어 우선 정렬). 자막은 앱 일반 다운로드 경로(`downloadUrl`, 페이지 Referer 포함)로 보내 영상과 같은 기본 이름 + `.ko.vtt`로 저장되게 할 것. 팝업 메뉴도 동일 처리.

### 🎬 확장 1.7.21 (2026-12-18, 앱 1.8.29 유지) — 플로팅 메뉴 미표시 진단 로깅 + 렌더 폴백
- **실제 문제**: javmit.com에서 플로팅 버튼을 눌러도 화질 메뉴가 안 뜸 (1.7.20 캡처 위임 후에도). 클릭 도달/메뉴 렌더/가시성 중 어디서 끊기는지 화면만으로 확정 불가.
- **방지 원칙**: UI 클릭·`openDropdown`·`getVideos` 콜백·메뉴 렌더 직후와 600ms 뒤의 rect/display/visibility/opacity/z-index/isConnected를 앱 디버그 로그(`bridgeLog`, 영구 로깅)에 남길 것. `getVideos` 콜백이 800ms 안에 안 오면 로컬 목록으로라도 메뉴를 렌더하고, enrich 단계 예외가 메뉴 표시를 막지 않게 감쌀 것. 메뉴/버튼 CSS에 visibility/opacity/pointer-events `!important`, 메뉴 top/left도 `!important`로 지정.

### 🎬 확장 1.7.22 (2026-12-18, 앱 1.8.29 유지) — javmit 사이트 CSS가 메뉴를 숨기던 문제 확정 수정
- **실제 원인 (1.7.21 진단 로그로 확정)**: 클릭 도달·메뉴 렌더·목록 17개까지 정상인데 메뉴 computed `display=none`, rect 0x0. javmit 커스텀 CSS `.single [class*="quality"]{display:none!important}`가 우리 메뉴 클래스 `easydl-quality-menu`(quality 포함)에 걸렸고, 명시도(0,2,0)가 우리 규칙(0,1,0)보다 높아 이김.
- **방지 원칙**: 우리 UI 클래스명에 사이트가 숨길 법한 일반 단어(quality 등)를 넣지 말 것 (`easydl-stream-menu`로 변경). 메뉴 display는 인라인 `!important`로도 지정해 사이트 스타일시트 `!important`를 이길 것.

### 🔄 v1.8.32 (2026-12-18) — HLS 타임아웃 후 페이지에서 다시 받아도 이어받기 (중복 `(1)` 파일 방지)
- **실제 문제**: HLS 다운로드가 타임아웃/일시정지된 뒤 같은 페이지에서 다시 받으면 기존 작업이 이어지지 않고 `파일 (1).mp4` 새 작업으로 처음부터 시작함 (실측 tasks.dat: MEYD-332 hanerix 작업 Paused + vibuxer `(1)` 작업 Downloading, 같은 페이지 sextb.net/r7te0huq4·같은 제목). 원인 3가지: (1) `WM_EXT_VIDEO`가 `!isHls`일 때만 `FindResumableTask`를 호출해 HLS를 이어받기 대상에서 제외, (2) 경로 매칭이 `.egpart`만 보고 HLS 세그먼트 캐시 `.hls_parts`를 진행 상태로 인정하지 않음, (3) HLS 스트림 URL은 방문마다 호스트/토큰이 회전해 URL 일치 매칭이 성립하지 않음. `GenerateUniqueSavePath`도 `.hls_parts`를 몰라 `(1)`을 붙임.
- **방지 원칙**: HLS도 이어받기 매칭 대상에 포함할 것. 매칭은 PikPak 식별자 → 정확/정규화(` (N)` 제거) 저장 경로 + 디스크 진행 상태(`.egpart` 또는 `.hls_parts`) → 정확 URL → 같은 페이지 URL + 같은 파일명(화질 접미사 포함) 순으로 할 것. 정규화 경로만으로 매칭할 때는 같은 페이지 URL을 요구해 동명 다른 영상을 이어받지 말 것. 재개 시 새 URL/Referer/쿠키와 함께 `isHls`·`playlistContent`·`playlistBaseUrl`도 갱신할 것. 세그먼트 캐시는 저장 경로 기준이라 기존 작업 경로를 유지하면 받은 세그먼트는 재사용됨.
- **추가 (같은 v1.8.32)**: 웹페이지에서 다시 받는 것뿐 아니라 앱에서 재시작/이어받기를 눌러도 다운로드 주소를 새로 받아 진행할 것. sextb 스트림 URL은 호스트/토큰이 회전·만료되는데, 확장으로 만든 작업은 `m_url`이 죽은 스트림 URL이고 페이지 URL은 `m_pageUrl`에만 있어 기존 `SextbExtractor::IsSupported(m_url)` 검사가 재개 시 추출을 건너뛰었음. `WorkerLoop` 시작 시 `m_url`/`m_pageUrl`/`m_originalUrl` 중 sextb 페이지 URL로 매번 재추출해 `m_url`/`m_referer`를 교체하고 낡은 `playlistContent`/`playlistBaseUrl`을 비울 것. 재추출 실패 시 기존 스트림 URL이 있으면 그것으로 시도할 것(바로 Error 금지). `.hls_parts` 캐시가 있으면 파일명을 바꾸지 말 것(캐시가 savePath 기준이라 이름이 바뀌면 받은 세그먼트가 고아가 됨). av01/123av도 `m_pageUrl`을 추출 소스로 인정할 것.
- **빌드/배포 (2026-12-18)**: MSBuild Release/x64 오류 0/경고 0, easydownload.exe 1,085,952 bytes v1.8.32.0 (확장 1.7.22 동봉). `dist\EasyDownload_v1.8.32_Setup.exe` 28,049,451 bytes + `Setup.zip` 27,794,576 bytes. deploy_programs.ps1로 ai-open.kr/programs 업로드 완료 (구 1.8.31 서버 파일 삭제, 라이브 200·크기 일치, versions.json easydownload 1.8.32). 설치와 재시작 이어받기 실기 확인은 사용자 몫.

### 🎬 v1.8.33 (2026-12-18) — sextb/HGLink 추출 시 플레이어 우선순위(hls4>hls3>hls2) 준수
- **실제 문제**: sextb.net/r7te0huq4 (MEYD-332) 재추출은 성공하는데 master.m3u8가 매번 502라 다운로드 에러. 플레이어 스크립트(unpacked)의 `links`는 `hls4`(`/stream/<token>/.../master.m3u8`, 플레이어 호스트 상대경로) → `hls3`(master.txt) → `hls2`(cdn-centaurus master.m3u8) 순으로 시도하는데, 추출기는 스크립트에서 처음 나오는 https .m3u8인 hls2만 골랐고 그 CDN이 502였음. 실측: hls4는 hanerix/audinifer 모두 200(422B), hls3/hls2는 502.
- **방지 원칙**: HGLink 계열 추출 시 unpacked 스크립트의 `links.hls4/hls3/hls2`를 플레이어와 같은 우선순위로 고르고, 상대경로 hls4는 플레이어 호스트 기준으로 절대 URL로 만들 것. 첫 https .m3u8 스캔은 폴백으로만 쓸 것.

### 🪟 v1.8.34 (2026-12-18) — 재시작 시 다운로드 창 표시 + 세부사항 로그 버튼
- **요청/문제**: 이어받기가 안 될 때 앱에서 재시작을 눌러도 다운로드 창이 안 떠서 진행 상황을 볼 수 없었고, 접속 시도/연결 중/다운로드 중/속도 같은 세부 로그를 볼 방법이 없었음. 실측: MEYD-332 재시작 시 주소 재추출·플레이리스트는 200인데 세그먼트(qooglecdn→tiktokcdn)가 대량 404로 누락 처리됨 (curl 단독으로는 대부분 200, 일부 세그먼트는 영구 404).
- **구현/방지 원칙**: (1) 목록에서 시작/재시작 시 다운로드 진행 창을 바로 띄울 것. (2) 진행 창에 `세부사항` 버튼을 두고, 누르면 창이 확장되며 작업별 로그(접속 시도, 주소 재추출, 플레이리스트, 이어받기 캐시, 세그먼트 실패 HTTP 상태/시도 횟수, 3초 간격 진행·속도, 병합/누락 결과)를 실시간 표시할 것. 로그는 `DownloadTask::AddLog` 링버퍼(1000줄, 시각 포함)에 쌓고 HLS는 `HlsLogCallback`으로 전달할 것. (3) 세그먼트 404는 호스트별 일시 실패일 수 있어 3회 백오프 재시도 후에도 재시도 큐(2단계)에서 다시 시도할 것 (영구 누락으로 큐에서 제외 금지).

### 🎞️ v1.8.35 (2026-12-18) — 없는 세그먼트는 다른 화질로 대체
- **실제 문제**: MEYD-332는 599/722 세그먼트가 캐시에 있는데 나머지 123개가 1080p(f3)에서 전부 404라 이어받기가 끝나지 않음. 실측: 같은 인덱스 세그먼트가 720p(f2)에서는 200, 480p(f1)도 대부분 200 — 화질별로 세그먼트가 유실된 CDN(qooglecdn→tiktokcdn) 문제.
- **방지 원칙**: 마스터 플레이리스트의 다른 화질 variant를 버리지 말고, 세그먼트가 404로 확정되면 같은 인덱스를 다음 화질(720p→480p)에서 받아 채울 것. 대체 화질 플레이리스트는 첫 누락 시점에 한 번만 lazy 로드하고, 세그먼트 수가 같을 때만 쓸 것. 세부 로그에 대체 사실을 남길 것.

### ⛔ v1.8.36 (2026-12-18) — 화질 대체(v1.8.35) 철회
- **사용자 지적**: 최고 화질 세그먼트가 없으면 못 받는 게 맞고, 낮은 화질로 받는 건 사용자가 알아서 정할 일. 다른 화질 세그먼트를 섞어 채우는 자동 대체는 하지 말 것 (파일도 깨짐). v1.8.35의 대체 로직 전부 제거, 없는 세그먼트는 세부 로그에 남기고 실패로 끝낼 것.

### ✅ v1.8.37 (2026-12-18) — 완료 작업 0% 표시 + 재시작 시 재다운로드 방지
- **실제 문제**: 완료된 ABF-043(파일 1,477,781,818B 존재)이 진행률 0%로 보여 사용자가 재시작했더니, 병합 후 삭제된 세그먼트 캐시 때문에 처음부터 다시 받기 시작함. tasks.dat에 바이트 수가 저장되지 않아 완료 작업이 0%로 로드되는 게 원인.
- **방지 원칙**: 완료 작업은 로드 시 디스크 파일 크기로 총량/받은량을 채워 100%로 표시할 것. 완료 상태 + 파일 존재 시 시작/재시작을 눌러도 다시 받지 말고 로그만 남길 것 (완성 파일 덮어쓰기 금지).

### 🔀 v1.8.38 (2026-12-18) — 이어받기/다시 받기 선택
- **요청**: 이어받을 수 있으면 이어받을지 다시 받을지 선택할 수 있게 할 것.
- **구현/방지 원칙**: 목록에서 시작/재시작 시 부분 데이터(HLS 세그먼트 캐시/.egpart/받은 바이트)가 있으면 선택 창(이어받기/처음부터 다시 받기/취소)을 띄울 것. 완료 파일이 있는 경우도 같은 창에서 다시 받기를 고를 수 있게 할 것 (이어받기=완료 파일 유지). 처음부터 다시 받기는 캐시·.egpart를 지우고 시작할 것.

### 📊 v1.8.39 (2026-12-18) — 분할 화면별 다운로드 여부·속도 표시
- **요청**: 각 분할 화면에 현재 다운받고 있는지 여부와 속도 표시.
- **구현/방지 원칙**: SegmentBar가 청크별 downloadedBytes 변화량으로 속도를 샘플링(0.5초 간격, EMA)해 각 칸에 번호와 함께 속도(MB/s·KB/s)를 표시하고, 2초 이상 변화 없으면 '대기', 완료면 '완료'로 표시할 것.

### 📉 v1.8.40 (2026-12-18) — 전송 실패 시 속도·남은 시간 멈춤 수정
- **실제 문제**: 세그먼트가 계속 실패하면 진행 콜백이 안 와서 전송속도와 남은 시간이 마지막 값에 고정돼 변하지 않음.
- **방지 원칙**: 속도는 마지막 바이트 증가 시점 기준으로 조회 시점에 감쇠시킬 것 (1.2초부터 줄어 3초면 0). 남은 시간도 감쇠된 속도로 계산해, 멈추면 속도 0·남은 시간 계산 불가로 표시될 것.

### 🧊 v1.8.41 (2026-12-18) — 세그먼트 CDN 버스트 스로틀링 쿨다운
- **실제 문제**: 598/722(82.8%)에서 멈춤. 남은 세그먼트는 간격 두고 단독 요청하면 200인데, 8개 워커가 몰아치면 전부 403/404로 스로틀링됨 (curl 실측). 재시도도 몰아쳐서 스로틀링이 풀리지 않음.
- **방지 원칙**: 세그먼트 403/404/410/429 실패 시 전체 워커가 3초 쿨다운을 공유해 멈췄다 재개할 것. 개별 백오프만으로는 버스트가 유지되므로 전역 쿨다운이 필요함.

### 🎚️ v1.8.42 (2026-12-18) — 동시 다운로드 개수 자동 조절
- **요청**: 속도가 오르면 동시 다운로드 개수를 늘리고, 오르지 않으면 줄일 것.
- **구현/방지 원칙**: HLS 워커는 최대 8개 중 활성 한도(시작 4)만 실제로 받고 나머지는 대기. 2초마다 총속도를 재서 속도 상승 시 한도 +1, 하락 시 -1, 세그먼트 실패 시 절반으로 축소, 안정 시 주기적으로 +1 탐색. 세그먼트는 남은 양이 가장 많은 구간에서 가져와 한도가 실제로 동시 연결 수를 제어하게 할 것. 조정 내역은 세부 로그에 남길 것.

### 🎚️ v1.8.43 (2026-12-18) — 동시 다운로드 A/B 측정 방식
- **사용자 정정**: 핵심은 동시 개수를 늘렸을 때 속도가 실제로 느는지 여부. 속도 증가가 없으면 늘릴 필요가 없음.
- **구현/방지 원칙**: 현재 개수에서 4초간 속도를 재고(기준), 1개 늘려 다시 4초 재서(시험) 10% 넘게 올랐을 때만 유지할 것. 안 오르면 되돌리고 그 개수를 상한으로 기억해 30초간 재탐색하지 말 것. 실패가 나면 절반으로 줄일 것. 단순히 속도 추세만 보고 늘리지 말 것.

### 🎞️ v1.8.44 (2026-12-18) — 재시작 시 사용자가 고른 화질 유지
- **실제 문제**: 720p(index-f2) 작업을 재시작하면 주소 재추출이 master를 가져오고 HLS가 최고 화질(1080p, index-f3)을 골라, 720p 작업이 실제로는 1080p 세그먼트를 받아 404에 막혔음. 용량이 같아 보인 이유도 이것.
- **방지 원칙**: 재추출 전에 기존 URL의 `index-fN` 변형을 기억하고, master에서 같은 변형을 선택할 것. 사용자가 고른 화질을 재시작이 임의로 올리지 말 것.

### 🎬 v1.8.45 / 확장 1.7.23 (2026-12-18) — javhd.today 지원
- **구조**: 시청 페이지 `data-embeds`에 base64 JSON으로 `streamNN.javhdz.today/embed_serverNN.php?p=TOKEN` 목록이 숨겨져 있고, 플레이어 페이지의 `var TOKEN`으로 `embed_serverNN.php?json=1&next=0&p=TOKEN`을 호출하면 `{"playlist":"/embed_serverNN.php?pl=HASH"}`를 주며, 그 URL이 HLS 매니페스트(세그먼트는 tiktokcdn .image 위장)를 서빙함. 재생 전에는 cross-origin iframe이라 확장 네트워크 감지가 못 봄.
- **구현/방지 원칙**: 확장은 `data-embeds`를 디코딩해 첫 embed_server URL을 재생 전에 보고하고, 앱 추출기(SextbExtractor에 통합)가 페이지/embed URL에서 플레이리스트까지 해결할 것. 재시작 시 페이지 URL에서 재추출되는 기존 경로를 그대로 탈 것. 매니페스트 URL에 .m3u8이 없는 사이트는 `embed_server...pl=` 패턴으로 감지할 것.

### 🎬 v1.8.46 (2026-12-18) — javhd 플레이리스트 URL 오인 수정
- **실제 문제**: 재생 중 감지된 `embed_server13.php?pl=HASH`(플레이리스트 자체)가 embed 플레이어 페이지로 오인돼 재추출이 실패하고 작업이 에러로 끝남. 로그에 "sextb 페이지"라고 찍힌 것도 같은 경로를 공유해서임.
- **방지 원칙**: `embed_server...?p=`만 플레이어 페이지로 보고, `pl=`은 HLS 플레이리스트로 직접 받을 것. 재추출 소스는 페이지 URL(javhd 시청 페이지)을 우선해 만료된 플레이리스트를 새로 받을 것. 로그 문구는 사이트명을 단정하지 말 것.

### 🎬 v1.8.47 (2026-12-18) — 부분 병합 금지 + pl= 쿼리 전파 금지
- **실제 문제**: 세그먼트가 누락돼도 90% 이상이면 병합해 완료로 표시해 용량이 모자란 파일이 나왔고, javhd 플레이리스트 ID(`pl=HASH`)가 모든 세그먼트 URL에 붙어 나갔음.
- **방지 원칙**: 누락 세그먼트가 있으면 병합하지 말고 실패로 끝내 캐시를 유지할 것. 플레이리스트 쿼리는 인증 토큰일 때만 세그먼트에 전파하고 `pl=` 같은 식별자는 전파하지 말 것.

### 🚫 절대 금지 — 불완전한 파일을 완료로 표시하지 말 것 (2026-12-18 사용자 직접 지시: "그런 개짓거리 다시는 하지 않도록 기록해")
- **사건**: 세그먼트가 누락돼도 90% 이상이면 병합해 완료로 표시하는 로직(`allowPartial404Merge`)을 Muse가 임의로 넣었고, 용량이 모자란 235MB 파일이 완료로 나와 사용자가 발견함. 넣은 날짜 기록조차 남기지 않았음.
- **원칙**: 다운로드가 불완전하면 불완전하다고 표시할 것. 누락 세그먼트가 있으면 병합/완료 처리 금지, 실패로 끝내고 캐시를 유지해 이어받을 수 있게 할 것. "대부분 받았으니 합쳐서 주자" 같은 임의의 타협 로직을 사용자 승인 없이 넣지 말 것. 화질 대체 금지와 같은 부류 — 없는 건 없는 것으로 두고, 어떻게 할지는 사용자가 정함.

### 🎬 v1.8.48 / 확장 1.7.24 (2026-12-18) — javhd 서버 선택
- **구조**: 시청 페이지 서버 버튼(Tubormax=vsembed 19분 파트, Mangocloud=vidara 61분 1080p, Myserver/BpServer=streamhg, STserver=streamtape mp4 한 파일, Limecloud=voe)마다 `data-embeds`가 따로 있음. 기본값 Tubormax는 조각 유실이 있었음.
- **구현/방지 원칙**: 확장은 모든 서버를 이름과 함께 보고해 사용자가 고르게 할 것. 앱 추출기는 json의 `playlist`/`src`/`media`를 모두 처리하고, 재시작 시 페이지 URL이 아니라 사용자가 고른 embed URL(m_originalUrl)에서 재추출해 서버 선택을 유지할 것. streamtape mp4는 HLS가 아닌 일반 파일로 받을 것.

## 공통 규칙: 설치 완료 전 프로그램 실행 금지 (2026-12-31 사용자 지시)
- 설치 프로그램(Setup)은 설치가 완전히 끝난 뒤에만 프로그램을 실행한다. 파일 복사·바로가기·시작프로그램 등록·제거 정보 등록이 끝나기 전에 프로그램 창(설정 창 포함)이 뜨면 안 된다.
- 실행은 설치 완료 화면의 "프로그램 실행" 체크박스(기본 체크)를 켠 상태로 완료 버튼을 눌렀을 때만 한다.
- 업데이트 설치 경로도 같다: 설치가 완전히 끝난 뒤에만 프로그램을 재실행한다.
- 단일 인스턴스 앱은 설치 중 실행되면 설정 창을 띄울 수 있으므로, 설치 중 앱을 실행해 검증/등록하는 방식은 금지한다. 검증은 --selftest 같은 창 없는 모드로 한다.
- 이 규칙은 모든 프로그램 공통이다. (EasyCapture v1.0.0에서 설치 완료 전에 프로그램 창이 먼저 떠서 사용자가 지적함 — 반복되는 문제라 공통사항으로 기록)
- **easyinstall의 `--register`/`--unregister` 자동 호출은 기본 꺼짐(opt-in)이다 (2026-12-31 사용자 결정, easyinstall v1.0.12).** 파일 연결·셸 메뉴 등록이 필요한 프로그램만 패키징 시 `package_dist.ps1 -Register`(또는 easyinstall CLI `--register 1`, GUI 체크박스)로 켠다. opt-in 현황: clearMax·easypic·easyzip(파일 연결/셸 메뉴), easycapture(시작프로그램 경로 갱신/해제), easyplayer(--unregister 파일 연결 정리). 나머지는 호출하지 않는다. 그래도 프로그램 진입부에서 `--register`/`--unregister`를 창 없이 처리하는 무음 처리는 방어선으로 유지한다.

### v1.8.60 --register/--unregister 무음 방어선 + opt-in OFF 패키징 (2026-12-31)
- 배경: easyinstall v1.0.12부터 설치기의 `--register`/`--unregister`
  자동 호출은 기본 꺼짐(opt-in)이다. EasyDownload는 파일 연결/셸
  메뉴 등록이 없어 opt-in OFF(호출 자체 없음)로 패키징한다.
- 수정: 진입부(`wWinMain` 맨 앞, 단일 인스턴스 검사보다 먼저)에
  `--register`/`--unregister` 정확히 하나의 인자일 때 창 없이
  즉시 종료하는 무음 방어선 추가. 구버전 설치기가 호출해도
  실행 중인 창을 앞으로 끌어오지 않는다. 버전 1.8.59 -> 1.8.60
  (`easydownload.rc`, `APP_VERSION_STR`). 확장 1.7.28 변경 없음.
- 검증: 빌드 오류/경고 0. `--register`/`--unregister` 직접 실행
  각각 즉시 종료(exit 0) + 레지스트리 스냅샷 무변화 + 실행 중인
  사용자 프로세스(PID 동일) 무접촉. Setup 메타데이터
  `runRegisterCommand=0` 확인(설치기가 호출하지 않음), 페이로드
  확장 manifest 1.7.28 확인. 임시 설치 검증은 사용자
  EasyDownload가 실행 중이라 하지 않았다: 설치기 `--update`
  경로는 같은 exe 이름 프로세스를 경로 무관하게 종료하므로
  임시 설치가 사용자 실행본을 죽인다.
- 배포: dist Setup.exe 28,331,341 / Setup.zip 28,067,062
  (2개만, bin\Release 입력, `-Register` 없음). programs 배포는
  별도 순차 처리. 설치는 사용자 몫.

### v1.8.61/확장 1.7.29 상대 URL 다운로드 경로 누적 수정 (2027-01-01)
- 증상: ai-open.kr/programs의 상대 href(downloads/File.exe) 클릭 시
  URL이 /programs/downloads/downloads/.../File.exe로 누적돼 실패.
  서버가 파일 경로에 HTML 폴백을 주는 경우, HTML 가드가 파일 URL을
  브라우저로 열어 상대 링크를 다시 클릭하면 한 단계씩 더 쌓였다.
- 수정: 확장 background.js가 모든 다운로드 URL을 url-utils.js의
  normalizeDownloadUrl(new URL 표준 해석 + 연속 중복 경로 세그먼트
  축소)로 정규화한다(인터셉트/컨텍스트 메뉴/downloadUrl 메시지).
  활성 탭이 다운로드 URL 자체면 pageUrl로 쓰지 않는다.
  앱 HTML 가드는 파일 URL 대신 원래 페이지(pageUrl/referer)를 연다.
- 검증: tests/extension_url.test.js 상대/절대/완전 URL, 누적 복구,
  쿼리/해시 케이스 통과. node --check 통과. MSBuild Release/x64
  오류 0/경고 0, exe 1,127,424 bytes v1.8.61.0, 확장 1.7.29 동봉
  (url-utils.js 포함 확인). Setup 28,347,148 / Setup.zip 28,082,377,
  programs 수동 배포·라이브 해시 확인. 설치·실기 확인은 사용자 몫.

### v1.8.62/확장 1.7.29 clearMax v1.39 방식 디자인 개선 (2027-01-01)
- 방식: 기존 UI 구조·리스트·탭·스크롤·입력 정렬·클릭 영역·렌더링
  보호(ListView 더블버퍼+드래그 선택, SegmentBar 더블버퍼+
  WM_ERASEBKGND 차단, 설정 탭 텍스처, 진행 라벨 100ms 갱신) 유지,
  카드형 전면 교체 없음. 기능·다운로드 로직·확장 코드 무변경
  (확장 1.7.29 그대로). 아이콘 기존 유지, 연보라 없음.
- 변경: 공통 `src/ui/UiTheme.h`(EasyZip v1.4.11 방식 적응) 신설.
  메인/다이얼로그 흰 배경, 파란 주요 버튼(원래 기본 버튼 ID 유지해
  Enter 동작 동일, 메인 새 다운로드 파랑·삭제 빨강 유지), 버튼
  오너드로우 더블버퍼링(모서리 회색 패치 제거), 리스트 내용 흰색,
  헤더 행 밝은 회색(테마 헤더가 NM_CUSTOMDRAW 항목 단계를 무시해
  헤더 서브클래스 더블버퍼 페인트, 클릭/리사이즈는 DefSubclassProc),
  콤보박스 밝은 회색(테마가 WM_CTLCOLOR를 덮어 콤보만 테마 끄기+
  WM_CTLCOLOREDIT/LISTBOX, 닫힌 칸/드롭다운 미선택 #F3F4F6),
  SegmentBar 어두운 남색→흰 배경+밝은 회색 빈 청크(부분 채움 라벨은
  채움 경계로 나눠 흰/회색 글자), 진행바 파랑(테마 끄기, 트랙 밝은
  회색), 상태바/탭/스크롤 트랙 밝은 회색(테마 실측 #F0F0F0 등),
  비활성 버튼 밝은 회색. 단일행 입력칸은 폰트 높이에 맞춰 재중심
  (분할 수 입력은 업다운 정렬 때문에 높이 유지).
- 검증: 실행 중 사용자 인스턴스(트레이)를 건드리지 않고 실제 exe
  다이얼로그 템플릿+실제 SegmentBar.cpp 하네스(D:\tmp\ed-ui-test)로
  전 창 캡처, 스크롤(메인/비디오 리스트 topIndex 이동), 좁은 창
  버튼 줄바꿈, 클릭 명령 수신, 콤보 드롭다운 열기/닫기(선택값
  불변), 입력칸 확대 캡처(높이 17/줄높이 15) 확인. 픽셀 샘플:
  배경/리스트 내용/입력칸 #FFFFFF, 주요 버튼 #2563EB, 헤더/콤보
  #F3F4F6, 탭 선택 #F9F9F9·미선택 #F3F3F3, 상태바/스크롤 트랙
  #F0F0F0, 스크롤 엄지 #858585(Windows 테마, 트랙만 밝은 회색),
  그룹박스 프레임 밝은 회색·내부는 배경(흰색/탭 #F9F9F9).
- 빌드: MSBuild Release/x64 오류 0/경고 0, exe 1,135,616 bytes
  v1.8.62.0 (PRODUCTVERSION 1,8,59 오기도 1,8,62로 정정).
  Setup 28,265,549 / Setup.zip 28,003,321 (dist 2개만, -Register
  없음), programs 수동 병합 배포·라이브 200·해시 확인
  (clearmax/tailremote 항목 보존, 구 v1.8.61 서버 파일 삭제).
  설치·실기 확인은 사용자 몫.

### v1.8.63/확장 1.7.29 clearMax v1.46 확정 기준 디자인 이식 (2027-01-01)
- 기준: clearMax v1.46 확정 디자인(흰 배경, 네모 모서리 반경 0,
  버튼·카드 그림자 없음, 흰 카드+옅은 테두리, 선택 탭 볼드+탭 사이
  "|" 구분선, 파란 체크박스, 본문 짙은 회색 #1F2937, 회색 면은
  #F4F5F7 밝은 중성 회색, 연보라 금지)을 EasyZip v1.4.12
  UiTheme에서 적응해 `src/ui/UiTheme.h` 전면 교체. 기존 UI 구조·
  리스트·탭·스크롤·입력 정렬·클릭 영역·렌더링 보호(더블버퍼링,
  부분 무효화) 유지, 기능·다운로드 로직·확장 코드 무변경
  (확장 1.7.29, `git diff -- extension` 출력 없음 확인).
- 실앱 캡처에서 발견·수정한 것 (격리 복사본 D:\tmp\ed163,
  뮤텍스/config.tst/tasks.tst/포트 18999 격리, 사용자 실제
  인스턴스는 건드리지 않음):
  1. 콤보 드롭다운 항목 높이 15px가 한글 폴백 글리프를 잘라
     행이 겹쳐 보임 → StyleControl 콤보에서 폰트 줄높이+여백으로
     CB_SETITEMHEIGHT(0) 상향(실측 15→21px, 닫힌 칸 높이 유지).
  2. 그룹박스 카드 내부를 불투명 흰색으로 채우면, 카드 안 형제
     컨트롤(안내 문구 등)이 그룹박스보다 z-순서 아래라 그룹박스가
     나중에 다시 그려질 때 문구가 덮여 사라짐 → 탭 스트립처럼
     제목 띠+카드 테두리만 그리고 카드 내부는 클립 제외
     (ExcludeClipRect)로 절대 칠하지 않음. 내부는 다이얼로그 흰
     배경 그대로.
  3. 설정 탭 전환이 InvalidateRect+UpdateWindow라 다이얼로그
     배경만 먼저 칠해지고 자식 컨트롤이 늦게 그려져 클릭 직후
     문구·버튼이 빠진 화면이 보임 → RedrawWindow(RDW_INVALIDATE|
     RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW) 동기 전체 다시그리기.
- 캡처 방법 교훈: 세션 0 PrintWindow는 빈 화면. DesktopMCP
  (사용자 세션 1)로 캡처 도구를 실행하되, 대상 앱이
  requireAdministrator라 캡처 도구에도 관리자 매니페스트를
  임베드(mt -outputresource)해야 자식 CreateProcess가 740
  (ERROR_ELEVATION_REQUIRED)으로 실패하지 않음. 가려진 창
  PrintWindow 캡처는 간헐적으로 타일이 비어 보일 수 있어(버튼·
  문구 일부 누락이 캡처마다 다름) 한 장으로 단정하지 말고
  반복 캡처+픽셀 샘플링으로 판정할 것. 강제
  RedrawWindow(RDW_ALLCHILDREN) 후 캡처도 페인트 순서 때문에
  같은 누락을 만들 수 있음.
- 검증: 메인(흰 배경/헤더 #F4F5F7/주요 버튼 파랑 픽셀 확인),
  리스트 스크롤 잔상 없음, 설정 탭 0~3, 콤보 드롭다운 열기·
  호버 선택 이동·글자 잘림 없음, 새 다운로드/비디오 다이얼로그,
  입력칸 확대 캡처 세로 정렬 확인.
- 빌드: MSBuild Release/x64 오류 0, exe 1,150,976 bytes v1.8.63.
  Setup 28,532,579 / Setup.zip 28,264,599 (dist 2개만, -Register
  없음). programs 배포·라이브 확인은 배포 단계에서 수행.
  설치·실기 확인은 사용자 몫.

### v1.8.65/확장 1.7.31 본체 꺼짐 시 확장 무간섭 (2027-01-01)
- 사용자 지시: 본체가 없으면 확장이 신경 끄고 브라우저가 알아서
  하게 할 것. 넘길 것도 없이 그냥 무시.
- 실제 문제: 다운로드 인터셉트는 ping 후 취소했지만, ping과 전송
  사이에 본체가 사라지면 취소된 크롬 다운로드가 유실됐고,
  컨텍스트 메뉴/영상 버튼/filecrypt 자동 진행은 본체 꺼짐을
  확인하지 않고 브리지를 호출해 실패만 남겼다.
- 수정: isAppRunning 캐시(3초)+결정 지점 강제 ping. 본체 꺼짐이면
  다운로드 취소·전송·영상 감지·뱃지·플로팅 버튼·filecrypt 진행을
  전부 하지 않음. 취소 후 전송 실패 시 chrome.downloads.download로
  브라우저에 되돌림(dedup 갱신으로 재가로채기 방지). 컨텍스트
  메뉴는 본체 꺼짐/전송 실패 시 브라우저 기본 다운로드로 폴백.
- 방지 원칙: 가로채기는 본체 도달이 확정된 뒤에만 하고, 취소한
  다운로드는 전송 성공이 확정될 때까지 브라우저로 되돌릴 경로를
  반드시 남길 것. 파일 URL을 탭으로 다시 여는 폴백 금지.
- 검증: node --check, 목 하네스 13개(꺼짐 무간섭/켜짐 가로채기/
  전송 실패 시 브라우저 복원/컨텍스트 메뉴/메시지/filecrypt) 통과.
- 빌드: MSBuild Release/x64 오류 0, exe 1,150,976 bytes v1.8.65.
  Setup 28,467,679 / Setup.zip 28,199,784 (dist 2개만).

### v1.8.66/확장 1.7.31 체크박스 체크 글리프 교체 (2027-01-01)
- 체크 모양을 손으로 그린 흰 선(Polyline)으로 그리지 말 것. 파란 채움은
  유지하고 Segoe MDL2 Assets CheckMark(U+E73E, 중간 상태는 U+E73C)를
  흰색·박스 중앙·CLEARTYPE으로 그린다. 구현은 src/ui/UiTheme.h
  PaintCheck. 라디오 네모 점은 그대로 둔다.
- 앱 UI만 변경, 브라우저 확장 코드 무변경(`git diff -- extension` 출력
  없음, 확장 1.7.31 유지). 버전 1.8.65 -> 1.8.66 (rc/resource.h).
- 검증: MSBuild Release/x64 오류 0, exe 1,150,976 bytes v1.8.66.0.
  격리 테스트 복사본(D:\tmp\ed1866, 뮤텍스/config.tst/tasks.tst/
  포트 18999 격리, 사용자 인스턴스 무접촉) 실행 + 실제 다이얼로그
  템플릿 하네스 설정 탭 캡처·확대본으로 글리프 모양 직접 확인.
- 배포: Setup 28,465,802 / Setup.zip 28,198,420 (dist 2개만,
  -Register 없음). programs 병합 배포(EasyDownload 항목만, 구
  v1.8.65 서버 파일 삭제, 수동 파일 보존, 라이브 200·크기·해시 확인).
  설치·실기 확인은 사용자 몫.

### v1.8.67/확장 1.7.32 javideo 세그먼트 fetch 타임아웃 (2027-01-03)
- ADN-165 1080p가 세그먼트 3개(idx 0,1,2) 받은 뒤 멈추: content.js fetchSegmentsInIframe의 fetch와 relay safeSend에 타임아웃이 없어 한 요청이 매달리면 워커가 영원히 멈추는 구조.
- 세그먼트 fetch에 AbortController 30초, relay에 Promise.race 30초 타임아웃 추가, 타임아웃 시 기존 3회 재시도로 진행. 100개마다 진행 로그, 최종 실패 세그먼트는 idx와 함께 로그(건너뛰기 없음, 불완전 완료 금지 유지).
- 버전 1.8.66 -> 1.8.67 (rc/resource.h), 확장 1.7.31 -> 1.7.32.

- v1.8.69/확장 1.7.33: javideo 이어받기 교착 수정. 확장이 0번부터 보내고 앱은 캐시된 앞부분(예: 1017/1715) 이후만 필요해 브리지 192MB 백프레셔가 캐시 구간으로 차서 정지하던 문제. 브리지가 wanted 인덱스 등록·이전 구간 폐기·wanted 상한 우회, 확장은 /hls-wanted 조회로 캐시 구간 건너뜀.
