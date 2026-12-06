#include "position.hpp"
#include "hotkey.hpp"
#include <windows.h>
#include <algorithm>
#include <cwchar>
#include <string>
#include <vector>

namespace {
enum { WindowList=101,Refresh,Copy,Show };
struct Target { HWND window; DWORD pid; std::wstring title; };
std::vector<Target> windows;
xyz::Reader reader;
xyz::Status status=xyz::Status::Waiting;
HWND mainWindow,combo,info,coords,copyButton,hud,showBox;
HFONT font,numberFont;
DWORD pid=0;
HWND game;
UINT hudKey=VK_OEM_PERIOD;
bool held=false;
int dpi=96;
ULONGLONG nextRefresh=0,copiedUntil=0;
std::wstring values,display;
int px(int n){return MulDiv(n,dpi,96);}
BOOL CALLBACK collect(HWND w,LPARAM) {
    if(!IsWindowVisible(w) || w==mainWindow || w==hud || (GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)) return TRUE;
    wchar_t title[200]{};
    if(!GetWindowTextW(w,title,200)) return TRUE;
    DWORD process=0; GetWindowThreadProcessId(w,&process);
    if(process && process!=GetCurrentProcessId()) windows.push_back({w,process,title});
    return TRUE;
}
void selectGame(int i) {
    game=nullptr; pid=0; copiedUntil=0; held=false;
    if(i>=0 && static_cast<size_t>(i)<windows.size()) {game=windows[i].window;pid=windows[i].pid;}
    reader.attach(pid);
    status=xyz::Status::Waiting;
    values.clear(); display.clear();
    SetWindowTextW(coords,L"—");
    EnableWindow(copyButton,FALSE);
    ShowWindow(hud,SW_HIDE);
}
void refresh() {
    nextRefresh=GetTickCount64()+3000;
    windows.clear(); EnumWindows(collect,0);
    SendMessageW(combo,CB_RESETCONTENT,0,0);
    int keep=-1,automatic=-1,count=0;
    for(size_t i=0;i<windows.size();++i) {
        const auto& w=windows[i];
        auto label=w.title+L"  ["+std::to_wstring(w.pid)+L"]";
        SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
        if(w.window==game && w.pid==pid) keep=static_cast<int>(i);
        if(!_wcsnicmp(w.title.c_str(),L"Americas",8)) {automatic=static_cast<int>(i);++count;}
    }
    int selected=keep>=0?keep:count==1?automatic:-1;
    SendMessageW(combo,CB_SETCURSEL,selected,0);
    selectGame(selected);
}
bool pollShortcut() {
    DWORD foregroundPid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&foregroundPid);
    bool down=hudKey && pid && foregroundPid==pid && (GetAsyncKeyState(hudKey)&0x8000);
    bool pressed=down && !held;
    held=down;
    if(pressed) {
        bool shown=SendMessageW(showBox,BM_GETCHECK,0,0)==BST_CHECKED;
        SendMessageW(showBox,BM_SETCHECK,shown?BST_UNCHECKED:BST_CHECKED,0);
    }
    return pressed;
}
void update() {
    if(!pid && GetTickCount64()>=nextRefresh && !SendMessageW(combo,CB_GETDROPPEDSTATE,0,0)) refresh();
    xyz::Position p{};
    status=reader.sample(p);
    bool ready=status==xyz::Status::Ready;
    if(ready) {
        wchar_t buffer[128];
        swprintf_s(buffer,L"%.3f, %.3f, %.3f",p.x,p.y,p.z); values=buffer;
        swprintf_s(buffer,L"X %.2f    Y %.2f    Z %.2f",p.x,p.y,p.z); display=buffer;
    } else { values.clear(); display=L"—"; }
    SetWindowTextW(coords,display.c_str());
    SetWindowTextW(info,!pid?L"Open the game or select its window above.":GetTickCount64()<copiedUntil && ready?
        L"XYZ copied to the clipboard.":xyz::description(status));
    EnableWindow(copyButton,ready);
    HWND foreground=GetForegroundWindow();
    DWORD frontPid=0; GetWindowThreadProcessId(foreground,&frontPid);
    bool inGame=pid && frontPid==pid;
    if(inGame && ready && SendMessageW(showBox,BM_GETCHECK,0,0)==BST_CHECKED) {
        POINT at{px(12),px(12)}; ClientToScreen(foreground,&at);
        SetWindowPos(hud,HWND_TOPMOST,at.x,at.y,px(410),px(38),SWP_NOACTIVATE|SWP_SHOWWINDOW);
        InvalidateRect(hud,nullptr,FALSE);
    } else ShowWindow(hud,SW_HIDE);
    if(status==xyz::Status::Exited && !SendMessageW(combo,CB_GETDROPPEDSTATE,0,0)) refresh();
}
void copy() {
    update();
    if(status!=xyz::Status::Ready || values.empty()) return;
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
    copiedUntil=GetTickCount64()+1800; update();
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
    auto old=SelectObject(dc,numberFont);rect.left+=px(10);
    DrawTextW(dc,display.c_str(),-1,&rect,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    SelectObject(dc,old);EndPaint(w,&ps);return 0;
}
LRESULT CALLBACK mainProc(HWND w,UINT msg,WPARAM a,LPARAM b) {
    switch(msg) {
        case WM_COMMAND:
            if(LOWORD(a)==Refresh) refresh();
            if(LOWORD(a)==WindowList && HIWORD(a)==CBN_SELCHANGE) selectGame(static_cast<int>(SendMessageW(combo,CB_GETCURSEL,0,0)));
            if(LOWORD(a)==Copy) copy();
            return 0;
        case WM_TIMER:
            if(a==1 || (a==2 && pollShortcut())) update();
            return 0;
        case WM_DESTROY: KillTimer(w,1); KillTimer(w,2); DestroyWindow(hud); PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
    SetProcessDPIAware();
    HDC dc=GetDC(nullptr);dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(nullptr,dc);
    wchar_t path[32768]{};
    DWORD len=GetModuleFileNameW(nullptr,path,32768);
    if(len && len<32768) {
        std::wstring ini(path,len);ini.resize(ini.find_last_of(L"\\/")+1);ini+=L"XYZ.ini";
        wchar_t setting[64]{};
        GetPrivateProfileStringW(L"Keyboard",L"ToggleHUD",L"Period",setting,64,ini.c_str());
        hudKey=xyz::parseHudKey(setting);
    }
    WNDCLASSW cls{}; cls.hInstance=instance;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);cls.lpfnWndProc=mainProc;cls.lpszClassName=L"TKFR.XYZ.Main";
    if(!RegisterClassW(&cls)) return 1;
    cls.lpfnWndProc=drawHud;cls.lpszClassName=L"TKFR.XYZ.HUD";
    if(!RegisterClassW(&cls)) return 1;
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r{0,0,px(480),px(174)};AdjustWindowRect(&r,style,FALSE);
    mainWindow=CreateWindowW(L"TKFR.XYZ.Main",L"TKFR XYZ",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
    hud=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED,L"TKFR.XYZ.HUD",L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if(!mainWindow || !hud) return 1;
    SetLayeredWindowAttributes(hud,0,226,LWA_ALPHA);
    font=CreateFontW(-px(16),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    numberFont=CreateFontW(-px(19),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    control(L"STATIC",L"Game window",0,14,10,200,20);
    combo=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,14,34,359,320,WindowList);
    control(L"BUTTON",L"Refresh",WS_TABSTOP,382,33,84,26,Refresh);
    coords=control(L"STATIC",L"—",0,14,70,454,26);
    SendMessageW(coords,WM_SETFONT,reinterpret_cast<WPARAM>(numberFont),TRUE);
    info=control(L"STATIC",L"",0,14,99,452,28);
    showBox=control(L"BUTTON",L"Show coordinates over the game",BS_AUTOCHECKBOX|WS_TABSTOP,14,134,287,28,Show);
    SendMessageW(showBox,BM_SETCHECK,BST_CHECKED,0);
    copyButton=control(L"BUTTON",L"Copy XYZ",WS_TABSTOP,358,133,108,29,Copy);
    refresh();update();SetTimer(mainWindow,1,100,nullptr);
    if(hudKey) SetTimer(mainWindow,2,15,nullptr);
    ShowWindow(mainWindow,show);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0) {
        if(!IsDialogMessageW(mainWindow,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    DeleteObject(numberFont);DeleteObject(font);return 0;
}
