#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>
#include <filesystem>
#include <string>
#include <array>

namespace fs = std::filesystem;
namespace {
struct Editor { const wchar_t* dll; const wchar_t* name; const wchar_t* formats; const wchar_t* detail; };
constexpr Editor editors[] = {
    {L"Studio.LevelEditor.dll", L"Уровни", L".level", L"Объекты, освещение, спавн и навигация"},
    {L"Studio.ActorEditor.dll", L"Модели и анимация", L".object   .ogf   .omf", L"Скелет, меши и клипы движения"},
    {L"Studio.TerrainEditor.dll", L"Ландшафт", L"Terrain", L"Рельеф, слои и кисти поверхности"},
    {L"Studio.ShaderEditor.dll", L"Шейдеры", L"shaders.xr", L"Библиотеки шейдеров и материалы"},
    {L"Studio.ParticlesEditor.dll", L"Частицы", L"particles.xr", L"Эмиттеры и группы эффектов"}
};
constexpr int count = int(std::size(editors));
int selected=0, hover=-1, result=-1;
constexpr int top=106, pitch=54;
RECT openButton{627,411,799,443};
void fill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void label(HDC dc,int x,int y,const wchar_t* value,int size,COLORREF color,int weight=400){
    HFONT font=CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    auto old=SelectObject(dc,font);
    SetTextColor(dc,color);
    TextOutW(dc,x,y,value,lstrlenW(value));
    SelectObject(dc,old);
    DeleteObject(font);
}
void paint(HWND hwnd){
    PAINTSTRUCT ps;
    HDC target=BeginPaint(hwnd,&ps);
    HDC dc=CreateCompatibleDC(target);
    auto bitmap=CreateCompatibleBitmap(target,820,462);
    auto old=SelectObject(dc,bitmap);
    SetBkMode(dc,TRANSPARENT);
    const auto text=RGB(230,231,233), dim=RGB(162,166,172), blue=RGB(25,112,198);
    fill(dc,{0,0,820,462},RGB(26,27,29));
    fill(dc,{0,0,820,51},RGB(39,40,43));
    fill(dc,{17,11,47,41},blue);
    label(dc,21,16,L"NA",15,text,700);
    label(dc,60,14,L"NetAnomaly Studio",17,text,600);
    label(dc,690,17,L"SDK   /   000112",13,dim);
    fill(dc,{17,69,801,380},RGB(18,19,21));
    fill(dc,{18,70,800,104},RGB(47,48,51));
    label(dc,37,78,L"Редактор",14,dim);
    label(dc,288,78,L"Рабочая область",14,dim);
    label(dc,637,78,L"Ресурсы",14,dim);
    for(int i=0;i<count;++i){
        int y=top+pitch*i;
        const auto& item=editors[i];
        fill(dc,{18,y,800,y+pitch-1}, i==selected?RGB(28,66,103):i==hover?RGB(57,59,63):RGB(36,37,40));
        if(i==selected)fill(dc,{18,y,21,y+pitch-1},RGB(55,155,255));
        wchar_t key[]={wchar_t('1'+i),0};
        label(dc,37,y+17,key,14,i==selected?text:dim);
        label(dc,65,y+16,item.name,16,text,600);
        label(dc,288,y+17,item.detail,14,i==selected?text:dim);
        label(dc,637,y+17,item.formats,14,dim);
    }
    label(dc,20,418,L"↑ ↓   Выбор       Enter   Открыть       Esc   Выход",13,dim);
    fill(dc,openButton,hover==count?RGB(42,136,224):blue);
    label(dc,645,417,L"Открыть редактор",15,RGB(255,255,255),600);
    BitBlt(target,0,0,820,462,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);EndPaint(hwnd,&ps);
}
LRESULT CALLBACK procedure(HWND wnd,UINT msg,WPARAM key,LPARAM data){
    switch(msg){
    case WM_PAINT:paint(wnd);return 0;
    case WM_CLOSE:DestroyWindow(wnd);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_KEYDOWN:
        if(key==VK_ESCAPE){DestroyWindow(wnd);return 0;}
        if(key==VK_RETURN){result=selected;DestroyWindow(wnd);return 0;}
        if(key==VK_DOWN)selected=(selected+1)%count;
        if(key==VK_UP)selected=(selected+count-1)%count;
        if(key>='1'&&key<'1'+count)selected=int(key-'1');
        InvalidateRect(wnd,nullptr,FALSE);return 0;
    case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
        POINT p{short(LOWORD(data)),short(HIWORD(data))};
        int hit=PtInRect(&openButton,p)?count:-1;
        if(p.x>=18&&p.x<800&&p.y>=top&&p.y<top+pitch*count)hit=(p.y-top)/pitch;
        if(msg==WM_MOUSEMOVE&&hover==hit)return 0;
        hover=hit;
        if(msg!=WM_MOUSEMOVE&&hit>=0){
            if(hit<count)selected=hit;
            if(hit==count||msg==WM_LBUTTONDBLCLK){result=selected;DestroyWindow(wnd);return 0;}
        }
        SetCursor(LoadCursor(nullptr,hit>=0?IDC_HAND:IDC_ARROW));
        InvalidateRect(wnd,nullptr,FALSE);return 0;
    }}
    return DefWindowProcW(wnd,msg,key,data);
}
int fail(const std::wstring& message){
    MessageBoxW(nullptr,message.c_str(),L"NetAnomaly Studio",MB_ICONERROR);
    return 1;
}
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR args,int){
    wchar_t path[32768];
    if(!GetModuleFileNameW(nullptr,path,32768))return 1;
    auto root=fs::path(path).parent_path();
    if(!SetCurrentDirectoryW(root.c_str()))return fail(L"Папка Studio недоступна.");
    WNDCLASSW cls{};
    cls.hInstance=instance;cls.lpfnWndProc=procedure;cls.style=CS_DBLCLKS;
    cls.lpszClassName=L"NetAnomalyStudio";
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls))return 1;
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT rect{0,0,820,462};
    AdjustWindowRect(&rect,style,FALSE);
    int w=rect.right-rect.left,h=rect.bottom-rect.top;
    HWND wnd=CreateWindowW(cls.lpszClassName,L"NetAnomaly Studio",style,
        (GetSystemMetrics(SM_CXSCREEN)-w)/2,(GetSystemMetrics(SM_CYSCREEN)-h)/2,w,h,nullptr,nullptr,instance,nullptr);
    if(!wnd)return 1;
    BOOL dark=TRUE;
    DwmSetWindowAttribute(wnd,20,&dark,sizeof(dark));
    ShowWindow(wnd,SW_SHOW);
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(result<0)return 0;
    const auto file=root/editors[result].dll;
    HMODULE module=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!module){
        auto error=GetLastError();
        return fail(L"Ошибка загрузки "+file.filename().wstring()+L" ("+std::to_wstring(error)+L"). Проверьте комплект библиотек Studio.");
    }
    using Run=int(WINAPI*)(char*);
    auto run=reinterpret_cast<Run>(GetProcAddress(module,"RunEditor"));
    if(!run)return fail(L"Модуль несовместим с этой версией Studio.");
    // The engine registers process-lifetime callbacks. Keep the module resident until CRT shutdown.
    return run(args);
}
