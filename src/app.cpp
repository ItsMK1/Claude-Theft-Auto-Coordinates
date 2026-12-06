#include "reading.hpp"
#include "sampler.hpp"
#include "hotkey.hpp"
#include "startup.hpp"
#include <windows.h>
#include <shellapi.h>
#include <memory>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

namespace {
enum { WindowList=101,Refresh,Copy,Show,CopyH,ShowH,AutoStart,OpenPanel,ExitSession };
constexpr wchar_t appName[]=L"Florinida Coords";
constexpr UINT trayMessage=WM_APP+3;
constexpr wchar_t windowClass[]=L"ClaudeTheftAutoCoordinates.Main";
bool watching=false,trayPresent=false;
std::wstring exePath;
HWND autoBox;
UINT taskbarCreated;
struct Target { HWND window; DWORD pid; std::wstring title; };
std::vector<Target> windows;
std::unique_ptr<xyz::Sampler> sampler;
xyz::Reading reading;
bool includeHeading=false,hudEnabled=true,hudVisible=false;
std::optional<bool> pendingCopy;
POINT hudOrigin{};
HWND mainWindow,combo,info,coords,copyButton,copyHeadingButton,hud,showBox,showHeadingBox;
HFONT font,numberFont;
DWORD pid=0;
HWND game;
UINT hudKey=VK_OEM_PERIOD;
bool held=false;
int dpi=96;
ULONGLONG nextRefresh=0,copiedUntil=0;
std::wstring display,infoText,copyNotice;
int px(int n){return MulDiv(n,dpi,96);}
BOOL CALLBACK collect(HWND w,LPARAM verified) {
    bool gameWindow=w==reinterpret_cast<HWND>(verified);
    if(!IsWindowVisible(w) || w==mainWindow || w==hud || (!gameWindow && (GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))) return TRUE;
    wchar_t title[200]{};
    if(!GetWindowTextW(w,title,200)) {
        if(!gameWindow) return TRUE;
        wcscpy_s(title,L"Game window");
    }
    DWORD process=0; GetWindowThreadProcessId(w,&process);
    if(process && process!=GetCurrentProcessId()) windows.push_back({w,process,title});
    return TRUE;
}
void selectGame(int i) {
    game=nullptr; pid=0; copiedUntil=0; held=false;
    if(i>=0 && static_cast<size_t>(i)<windows.size()) {game=windows[i].window;pid=windows[i].pid;}
    pendingCopy.reset();
    reading={};
    sampler->select(pid);
    if(pid && hudKey) SetTimer(mainWindow,2,15,nullptr);
    else KillTimer(mainWindow,2);
}
void refresh(HWND preferred=nullptr) {
    nextRefresh=GetTickCount64()+3000;
    windows.clear(); EnumWindows(collect,reinterpret_cast<LPARAM>(preferred?preferred:game));
    SendMessageW(combo,CB_RESETCONTENT,0,0);
    int keep=-1,automatic=-1,count=0;
    for(size_t i=0;i<windows.size();++i) {
        const auto& w=windows[i];
        auto label=w.title+L"  ["+std::to_wstring(w.pid)+L"]";
        SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
        if(preferred && preferred==w.window) automatic=static_cast<int>(i);
        if(w.window==game && w.pid==pid) keep=static_cast<int>(i);
        if(!watching && !_wcsnicmp(w.title.c_str(),L"Americas",8)) {automatic=static_cast<int>(i);++count;}
    }
    int selected=keep>=0?keep:(preferred || count==1)?automatic:-1;
    SendMessageW(combo,CB_SETCURSEL,selected,0);
    if(keep<0) selectGame(selected);
}
bool pollShortcut() {
    DWORD foregroundPid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&foregroundPid);
    bool down=hudKey && pid && foregroundPid==pid && (GetAsyncKeyState(hudKey)&0x8000);
    bool pressed=down && !held;
    held=down;
    return pressed;
}
void showMode(bool heading,bool enabled) {
    includeHeading=heading;
    hudEnabled=enabled;
    SendMessageW(showBox,BM_SETCHECK,enabled && !heading?BST_CHECKED:BST_UNCHECKED,0);
    SendMessageW(showHeadingBox,BM_SETCHECK,enabled && heading?BST_CHECKED:BST_UNCHECKED,0);
}
void setEnabled(HWND button,bool enabled) {
    if((IsWindowEnabled(button)!=FALSE)!=enabled) EnableWindow(button,enabled);
}
void render() {
    bool ready=reading.status==xyz::Status::Ready;
    auto next=ready?xyz::formatReading(reading.position,includeHeading,false):L"—";
    bool changed=next!=display;
    if(changed) {
        display=std::move(next);
        SetWindowTextW(coords,display.c_str());
    }
    const wchar_t* message=!pid?L"Open the game or select its window above.":
        GetTickCount64()<copiedUntil && ready?copyNotice.c_str():xyz::description(reading.status);
    if(infoText!=message) {infoText=message;SetWindowTextW(info,message);}
    setEnabled(copyButton,ready);
    setEnabled(copyHeadingButton,ready && reading.position.heading.has_value());

    HWND foreground=GetForegroundWindow();
    DWORD frontPid=0;
    GetWindowThreadProcessId(foreground,&frontPid);
    if(hudEnabled && ready && pid==frontPid) {
        POINT at{px(12),px(12)};
        ClientToScreen(foreground,&at);
        if(!hudVisible || at.x!=hudOrigin.x || at.y!=hudOrigin.y) {
            SetWindowPos(hud,HWND_TOPMOST,at.x,at.y,px(570),px(58),SWP_NOACTIVATE|SWP_SHOWWINDOW);
            hudOrigin=at;
        }
        if(changed || !hudVisible) InvalidateRect(hud,nullptr,FALSE);
        hudVisible=true;
    } else if(hudVisible) {
        ShowWindow(hud,SW_HIDE);
        hudVisible=false;
    }
}
void copySample(bool heading) {
    if(reading.status!=xyz::Status::Ready) return;
    auto values=xyz::formatReading(reading.position,heading,true);
    if(values.empty()) return;
    size_t bytes=(values.size()+1)*sizeof(wchar_t);
    auto memory=GlobalAlloc(GMEM_MOVEABLE,bytes);
    void* dest=memory?GlobalLock(memory):nullptr;
    bool success=false;
    if(dest) {
        memcpy(dest,values.c_str(),bytes);GlobalUnlock(memory);
        if(OpenClipboard(mainWindow)) {
            success=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory)!=nullptr;
            CloseClipboard();
        }
    }
    if(!success) {if(memory) GlobalFree(memory); MessageBeep(MB_ICONWARNING);return;}
    copiedUntil=GetTickCount64()+1800;
    copyNotice=heading?L"XYZH copied to the clipboard.":L"XYZ copied to the clipboard.";
}
HWND control(const wchar_t* cls,const wchar_t* label,DWORD style,int x,int y,int w,int h,int id=0) {
    auto child=CreateWindowW(cls,label,WS_CHILD|WS_VISIBLE|style,px(x),px(y),px(w),px(h),mainWindow,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
    return child;
}
LRESULT CALLBACK drawHud(HWND w,UINT msg,WPARAM a,LPARAM b) {
    if(msg==WM_NCHITTEST) return HTTRANSPARENT;
    if(msg!=WM_PAINT) return DefWindowProcW(w,msg,a,b);
    PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT rect;GetClientRect(w,&rect);
    FillRect(dc,&rect,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(238,247,243));
    auto old=SelectObject(dc,font);
    rect.left+=px(10);
    RECT title=rect; title.top+=px(3); title.bottom=px(25);
    DrawTextW(dc,appName,-1,&title,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    rect.top=title.bottom;
    SelectObject(dc,numberFont);
    DrawTextW(dc,display.c_str(),-1,&rect,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    SelectObject(dc,old);EndPaint(w,&ps);return 0;
}
void tray(bool add) {
    NOTIFYICONDATAW icon{sizeof(icon)};
    icon.hWnd=mainWindow;
    icon.uID=1;
    icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
    icon.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    icon.uCallbackMessage=trayMessage;
    wcscpy_s(icon.szTip,appName);
    trayPresent=Shell_NotifyIconW(add?NIM_ADD:NIM_DELETE,&icon)!=FALSE && add;
}
void openPanel() {
    ShowWindow(mainWindow,SW_RESTORE);
    SetForegroundWindow(mainWindow);
}
LRESULT CALLBACK mainProc(HWND w,UINT msg,WPARAM a,LPARAM b) {
    if(taskbarCreated && msg==taskbarCreated && watching) {tray(true);return 0;}
    switch(msg) {
        case WM_COMMAND:
            if(LOWORD(a)==OpenPanel) {openPanel();return 0;}
            if(LOWORD(a)==ExitSession) {DestroyWindow(w);return 0;}
            if(LOWORD(a)==AutoStart) {
                bool enable=SendMessageW(autoBox,BM_GETCHECK,0,0)==BST_CHECKED;
                auto result=xyz::startup::configure(exePath,enable);
                if(result!=ERROR_SUCCESS) {
                    MessageBoxW(w,result==ERROR_FILENAME_EXCED_RANGE?L"Move the app to a shorter folder path and try again.":
                        L"Windows could not update the sign-in setting for this account.",L"Automatic startup",MB_OK|MB_ICONWARNING);
                }
                watching=xyz::startup::registered(exePath);
                SendMessageW(autoBox,BM_SETCHECK,watching?BST_CHECKED:BST_UNCHECKED,0);
                sampler->autoDetect(watching);
                tray(watching);
            }
            if(LOWORD(a)==Refresh) refresh();
            if(LOWORD(a)==WindowList && HIWORD(a)==CBN_SELCHANGE)
                selectGame(static_cast<int>(SendMessageW(combo,CB_GETCURSEL,0,0)));
            if(LOWORD(a)==Show || LOWORD(a)==ShowH) {
                bool heading=LOWORD(a)==ShowH;
                showMode(heading,SendMessageW(heading?showHeadingBox:showBox,BM_GETCHECK,0,0)==BST_CHECKED);
            }
            if(LOWORD(a)==Copy || LOWORD(a)==CopyH) {
                pendingCopy=LOWORD(a)==CopyH;
                sampler->requestFresh();
            }
            render();
            return 0;
        case xyz::gameFoundMessage: {
            HWND candidate=reinterpret_cast<HWND>(b);
            DWORD owner=0;
            GetWindowThreadProcessId(candidate,&owner);
            if(watching && !pid && owner==static_cast<DWORD>(a) && !SendMessageW(combo,CB_GETDROPPEDSTATE,0,0))
                refresh(candidate);
            return 0;
        }
        case trayMessage:
            if(b==WM_LBUTTONDBLCLK) openPanel();
            if(b==WM_RBUTTONUP) {
                HMENU popup=CreatePopupMenu();
                AppendMenuW(popup,MF_STRING,OpenPanel,L"Open Florinida Coords");
                AppendMenuW(popup,MF_STRING,ExitSession,L"Exit for this session");
                POINT at{};GetCursorPos(&at);SetForegroundWindow(w);
                TrackPopupMenu(popup,TPM_RIGHTBUTTON,at.x,at.y,0,w,nullptr);
                DestroyMenu(popup);
                PostMessageW(w,WM_NULL,0,0);
            }
            return 0;
        case xyz::readingMessage:
            if(sampler && sampler->take(reading)) {
                if(pendingCopy.has_value()) {copySample(*pendingCopy);pendingCopy.reset();}
                if(reading.status==xyz::Status::Exited) {
                    selectGame(-1);
                    nextRefresh=0;
                }
                render();
            }
            return 0;
        case WM_TIMER:
            if(a==2 && pollShortcut()) {
                showMode(includeHeading,!hudEnabled);
                render();
            }
            if(a==1 && !pid && IsWindowVisible(w) && GetTickCount64()>=nextRefresh && !SendMessageW(combo,CB_GETDROPPEDSTATE,0,0)) {
                refresh();
                render();
            }
            return 0;
        case WM_CLOSE:
            if(watching && trayPresent) {ShowWindow(w,SW_HIDE);return 0;}
            return DefWindowProcW(w,msg,a,b);
        case WM_DESTROY:
            if(trayPresent) tray(false);
            KillTimer(w,1); KillTimer(w,2);
            sampler.reset();
            DestroyWindow(hud);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show) {
    const bool background=args && wcscmp(args,L"--watch")==0;
    HANDLE single=CreateMutexW(nullptr,FALSE,L"Local\\ClaudeTheftAutoCoordinates.Panel");
    if(!single) return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS) {
        if(!background) {
            HWND existing=nullptr;
            for(int attempt=0;!existing && attempt<20;++attempt) {
                existing=FindWindowW(windowClass,nullptr);
                if(!existing) Sleep(50);
            }
            if(existing) PostMessageW(existing,WM_COMMAND,OpenPanel,0);
        }
        CloseHandle(single);
        return 0;
    }
    SetProcessDPIAware();
    HDC dc=GetDC(nullptr);dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(nullptr,dc);
    wchar_t path[32768]{};
    DWORD len=GetModuleFileNameW(nullptr,path,32768);
    if(len && len<32768) {
        exePath.assign(path,len);
        std::wstring ini(path,len);ini.resize(ini.find_last_of(L"\\/")+1);ini+=L"XYZ.ini";
        wchar_t setting[64]{};
        GetPrivateProfileStringW(L"Keyboard",L"ToggleHUD",L"Period",setting,64,ini.c_str());
        hudKey=xyz::parseHudKey(setting);
    }
    watching=!exePath.empty() && xyz::startup::registered(exePath);
    if(background && !watching) return 0;
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW cls{}; cls.hInstance=instance;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);cls.lpfnWndProc=mainProc;cls.lpszClassName=windowClass;
    if(!RegisterClassW(&cls)) return 1;
    cls.lpfnWndProc=drawHud;cls.lpszClassName=L"TKFR.XYZ.HUD";
    if(!RegisterClassW(&cls)) return 1;
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r{0,0,px(580),px(215)};AdjustWindowRect(&r,style,FALSE);
    mainWindow=CreateWindowW(windowClass,appName,style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
    hud=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED,L"TKFR.XYZ.HUD",L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if(!mainWindow || !hud) return 1;
    SetLayeredWindowAttributes(hud,0,226,LWA_ALPHA);
    font=CreateFontW(-px(16),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    numberFont=CreateFontW(-px(19),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    control(L"STATIC",L"Game window",0,14,10,200,20);
    combo=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,14,34,459,320,WindowList);
    control(L"BUTTON",L"Refresh",WS_TABSTOP,482,33,84,26,Refresh);
    coords=control(L"STATIC",L"—",0,14,70,552,26);
    SendMessageW(coords,WM_SETFONT,reinterpret_cast<WPARAM>(numberFont),TRUE);
    info=control(L"STATIC",L"",0,14,99,552,28);
    showBox=control(L"BUTTON",L"Show XYZ",BS_AUTOCHECKBOX|WS_TABSTOP,14,134,112,30,Show);
    showHeadingBox=control(L"BUTTON",L"Show XYZH",BS_AUTOCHECKBOX|WS_TABSTOP,142,134,123,30,ShowH);
    copyButton=control(L"BUTTON",L"Copy XYZ",WS_TABSTOP,316,133,116,31,Copy);
    copyHeadingButton=control(L"BUTTON",L"Copy XYZH",WS_TABSTOP,442,133,124,31,CopyH);
    autoBox=control(L"BUTTON",L"Automatically show coordinates when the game starts",BS_AUTOCHECKBOX|WS_TABSTOP,14,174,550,30,AutoStart);
    SendMessageW(autoBox,BM_SETCHECK,watching?BST_CHECKED:BST_UNCHECKED,0);
    showMode(false,true);
    sampler=std::make_unique<xyz::Sampler>(mainWindow);
    sampler->autoDetect(watching);
    if(watching) tray(true);
    refresh();render();SetTimer(mainWindow,1,250,nullptr);
    if(!background || !trayPresent) ShowWindow(mainWindow,show);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0) {
        if(!IsDialogMessageW(mainWindow,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    CloseHandle(single);DeleteObject(numberFont);DeleteObject(font);return 0;
}
