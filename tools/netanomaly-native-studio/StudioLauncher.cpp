#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <string>
#include "LauncherModel.h"

namespace fs = std::filesystem;
using namespace NetAnomaly::Studio;
namespace
{
constexpr int Width = 1100, Height = 688;
constexpr int SearchId = 100, ViewId = 101;
constexpr COLORREF Background = RGB(19,19,19), Raised = RGB(32,32,32), Panel = RGB(25,25,25);
constexpr COLORREF Border = RGB(58,58,58), Text = RGB(234,234,234), Quiet = RGB(165,165,165);
constexpr COLORREF Accent = RGB(32,101,239), Select = RGB(31,53,91);
constexpr std::array<Category,4> Categories{Category::All,Category::World,Category::Characters,Category::Visuals};
constexpr std::array<const wchar_t*,4> Labels{L"Все инструменты",L"Мир",L"Персонажи",L"Визуал"};
constexpr std::array<const wchar_t*,4> Detail{L"Сцены и авторинг",L"Уровни и рельеф",L"Меши и скелеты",L"Материалы и частицы"};

struct App
{
    HWND Window = nullptr, Search = nullptr, View = nullptr, Open = nullptr, Cancel = nullptr;
    HFONT Normal = nullptr, DetailFont = nullptr, Bold = nullptr, Heading = nullptr, ControlFont = nullptr;
    HBRUSH EditBackground = nullptr;
    fs::path Root, Project;
    std::vector<fs::path> Recent;
    UINT Dpi = 96;
    std::size_t CategoryIndex = 0, Selection = 0;
    int Hover = -1;
    int Result = -1;
    std::vector<std::size_t> Visible = Filter(Category::All, L"");
    std::array<bool,Tools.size()> Present{};
};
App State;

void LoadProjects()
{
    State.Recent.clear();
    std::error_code Error;
    for (const auto& Entry : fs::directory_iterator(State.Root / L"Projects", Error))
    {
        if (Entry.is_directory(Error) && !Entry.is_symlink(Error) &&
            fs::is_regular_file(Entry.path() / L"fs.ltx", Error))
        {
            State.Recent.push_back(Entry.path());
        }
    }
    std::sort(State.Recent.begin(), State.Recent.end(), [](const auto& A, const auto& B)
    {
        std::error_code Ec;
        return fs::last_write_time(A, Ec) > fs::last_write_time(B, Ec);
    });
}

void CreateProject()
{
    const auto Parent = State.Root / L"Projects";
    std::error_code Error;
    fs::create_directories(Parent, Error);
    for (int Index = 1; !Error && Index <= 9999; ++Index)
    {
        const auto Path = Parent / (L"Studio_" + std::to_wstring(Index));
        if (!fs::create_directory(Path, Error))
        {
            continue;
        }
        SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        for (const auto* Folder : {L"gamedata", L"rawdata", L"import", L"temp", L"logs", L"_appdata_studio_"})
        {
            if (wcscmp(Folder,L"gamedata")==0 || wcscmp(Folder,L"rawdata")==0)
            {
                fs::copy(State.Root / Folder, Path / Folder, fs::copy_options::recursive | fs::copy_options::skip_symlinks, Error);
            }
            else
            {
                fs::create_directory(Path / Folder, Error);
            }
            if (Error)
            {
                break;
            }
        }
        if (!Error)
        {
            fs::copy_file(State.Root / L"ActorEditorLevel.cform", Path / L"ActorEditorLevel.cform", Error);
        }
        if (!Error && fs::copy_file(State.Root / L"fs.ltx", Path / L"fs.ltx", Error))
        {
            State.Project = Path;
            LoadProjects();
            InvalidateRect(State.View, nullptr, FALSE);
            return;
        }
        break;
    }
    MessageBoxW(State.Window, L"Не удалось создать проект. Проверьте папку данных и свободное место.", L"NetAnomaly Studio", MB_ICONERROR);
}

int Px(int value) { return MulDiv(value,static_cast<int>(State.Dpi),96); }
int Logical(int value) { return MulDiv(value,96,static_cast<int>(State.Dpi)); }

void Fill(HDC dc, RECT r, COLORREF color)
{
    HBRUSH b=CreateSolidBrush(color); FillRect(dc,&r,b); DeleteObject(b);
}
void Edge(HDC dc, RECT r, COLORREF color)
{
    HBRUSH b=CreateSolidBrush(color); FrameRect(dc,&r,b); DeleteObject(b);
}
void TextAt(HDC dc, RECT r, std::wstring_view value, HFONT font, COLORREF color, UINT flags=DT_LEFT)
{
    const auto old=SelectObject(dc,font);
    SetTextColor(dc,color); SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,value.data(),static_cast<int>(value.size()),&r,flags|DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
    SelectObject(dc,old);
}
void Segment(HDC dc,int x,int y,int u,int v,COLORREF color,int size=1)
{
    const auto pen=CreatePen(PS_SOLID,size,color); const auto old=SelectObject(dc,pen);
    MoveToEx(dc,x,y,nullptr); LineTo(dc,u,v); SelectObject(dc,old); DeleteObject(pen);
}
void Poly(HDC dc,const POINT* p,int count,COLORREF color)
{
    const auto b=CreateSolidBrush(color);const auto old=SelectObject(dc,b);
    const auto oldPen=SelectObject(dc,GetStockObject(NULL_PEN));Polygon(dc,p,count);
    SelectObject(dc,oldPen); SelectObject(dc,old); DeleteObject(b);
}
RECT Tile(std::size_t n)
{
    const int x=247+static_cast<int>(n%3)*275,y=129+static_cast<int>(n/3)*187;
    return RECT{x,y,x+257,y+171};
}
RECT CategoryRow(std::size_t n)
{
    const int y=121+static_cast<int>(n)*62;
    return RECT{16,y,222,y+54};
}
void Thumbnail(HDC dc, RECT r, std::size_t id)
{
    const COLORREF shade[]={RGB(76,119,160),RGB(164,147,121),RGB(101,137,104),RGB(154,116,79),RGB(141,120,168)};
    const COLORREF c=shade[id];
    for(int y=r.top;y<r.bottom;y+=3)
    {
        const int n=(y-r.top)*15/(r.bottom-r.top);
        Fill(dc,{r.left,y,r.right,std::min<LONG>(r.bottom,y+3)},RGB(20+n,24+n,29+n));
    }
    const int x=(r.left+r.right)/2,y=r.top+64;
    for(int i=-2;i<=2;++i) Segment(dc,x+i*27,y+37,x+i*18,y+3,RGB(56,60,65));
    for(int i=0;i<4;++i) Segment(dc,x-87+i*7,y+37-i*9,x+87-i*7,y+37-i*9,RGB(56,60,65));
    if(id==0)
    {
        const POINT floor[]{{x-67,y+5},{x+23,y+5},{x+68,y+26},{x-30,y+26}};
        const POINT wall[]{{x-45,y-48},{x+9,y-48},{x+9,y+8},{x-45,y+8}};
        const POINT side[]{{x+9,y-48},{x+44,y-24},{x+44,y+22},{x+9,y+8}};
        Poly(dc,floor,4,RGB(52,67,81));Poly(dc,wall,4,c); Poly(dc,side,4,RGB(54,85,112));
        for(int i=0;i<5;++i) Fill(dc,{x-38+i*10,y-35,x-32+i*10,y-12},RGB(29,40,52));
    }
    else if(id==1)
    {
        const std::array<POINT,9> p{{{x-62,y-6},{x-39,y-26},{x-8,y-42},{x+28,y-29},{x+58,y-12},{x-39,y+6},{x-47,y+35},{x+25,y+9},{x+40,y+34}}};
        const POINT body[]{{x-63,y-3},{x-38,y-36},{x,y-52},{x+38,y-37},{x+59,y-11},{x+31,y+4},{x-28,y+1}};
        Poly(dc,body,7,RGB(71,63,54));
        for(std::size_t i=0;i+1<5;++i) Segment(dc,p[i].x,p[i].y,p[i+1].x,p[i+1].y,c,3);
        for(const auto limb : {std::array<int,3>{1,5,6},std::array<int,3>{3,7,8}})
        {
            for(int i=0;i<2;++i) Segment(dc,p[limb[i]].x,p[limb[i]].y,p[limb[i+1]].x,p[limb[i+1]].y,c,3);
        }
        for(const auto& pt:p)Fill(dc,{pt.x-2,pt.y-2,pt.x+3,pt.y+3},RGB(229,212,182));
    }
    else if(id==2)
    {
        const POINT a[]{{x-88,y+19},{x-42,y-27},{x-12,y+4},{x+31,y-43},{x+89,y+18}};
        const POINT b[]{{x-42,y-27},{x-29,y+17},{x+31,y-43},{x+49,y+17}};
        Poly(dc,a,5,c); Poly(dc,b,4,RGB(68,96,70));
        for(int i=0;i<3;++i) Segment(dc,x-66+i*29,y+18,x-37+i*29,y-1,c);
    }
    else if(id==3)
    {
        for(int rad=42;rad>0;--rad)
        {
            const int v=(42-rad)*2;
            auto brush=CreateSolidBrush(RGB(68+v,52+v,37+v));auto old=SelectObject(dc,brush);
            auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
            Ellipse(dc,x-rad-(42-rad)/4,y-rad-(42-rad)/4,x+rad-(42-rad)/4,y+rad-(42-rad)/4);
            SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(brush);
        }
    }
    else
    {
        for(int i=0;i<25;++i)
        {
            const int xx=x+(i*53)%136-68, yy=y+(i*17)%69-34, z=i%3+2;
            Fill(dc,{xx-z,yy-z,xx+z,yy+z},i%3?c:RGB(191,176,223));
        }
    }
}

void DrawView(HWND wnd)
{
    PAINTSTRUCT ps{}; HDC target=BeginPaint(wnd,&ps); RECT cr{};GetClientRect(wnd,&cr);
    if(cr.right<=0 || cr.bottom<=0){EndPaint(wnd,&ps);return;}
    HDC dc=CreateCompatibleDC(target);HBITMAP image=CreateCompatibleBitmap(target,cr.right,cr.bottom);
    if(!dc||!image)
    {
        if(image)DeleteObject(image);
        if(dc)DeleteDC(dc);
        Fill(target,cr,Background);EndPaint(wnd,&ps);return;
    }
    const auto old=SelectObject(dc,image);
    SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,Width,Height,nullptr);
    SetViewportExtEx(dc,Px(Width),Px(Height),nullptr);
    Fill(dc,{0,0,Width,Height},Background);
    Fill(dc,{0,0,Width,43},Raised);TextAt(dc,{18,0,900,43},L"NETANOMALY STUDIO  /  SDK 000112",State.Bold,Text);
    TextAt(dc,{873,0,1080,43},L"LOST ZONE",State.DetailFont,Quiet,DT_RIGHT);
    Fill(dc,{0,43,Width,44},Border);
    Fill(dc,{0,44,232,553},Panel);
    TextAt(dc,{17,63,220,110},L"Инструменты",State.Heading,Text);
    for(std::size_t i=0;i<Categories.size();++i)
    {
        RECT row=CategoryRow(i);
        Fill(dc,row,State.CategoryIndex==i?Select:Raised);
        Edge(dc,row,State.CategoryIndex==i?Accent:Border);
        if(State.CategoryIndex==i)Fill(dc,{row.left,row.top,row.left+3,row.bottom},Accent);
        TextAt(dc,{row.left+13,row.top+3,row.right-4,row.top+29},Labels[i],State.Bold,Text);
        TextAt(dc,{row.left+13,row.top+29,row.right-4,row.bottom-3},Detail[i],State.DetailFont,Quiet);
    }
    TextAt(dc,{17,372,222,404},L"Недавние проекты",State.Bold,Quiet);
    for (int Row = 0; Row < 4 && Row <= int(State.Recent.size()); ++Row)
    {
        const auto& Path = Row ? State.Recent[Row-1] : State.Root;
        int Y = 406 + Row*34;
        if (State.Project == Path)
        {
            Fill(dc,{16,Y,222,Y+32},Select);
        }
        TextAt(dc,{26,Y,220,Y+32},Row ? Path.filename().native() : L"Базовый комплект",State.Normal,Text);
    }
    Fill(dc,{670,641,821,675},Panel);
    TextAt(dc,{670,641,821,675},L"+ Создать проект",State.Normal,Text,DT_CENTER);
    TextAt(dc,{247,91,1060,118},L"РАБОЧАЯ ОБЛАСТЬ",State.DetailFont,Quiet);
    if(State.Visible.empty())
        TextAt(dc,{248,164,1068,216},L"Ничего не найдено. Измените запрос или категорию.",State.Normal,Quiet,DT_CENTER);
    for(std::size_t n=0;n<State.Visible.size();++n)
    {
        const auto id=State.Visible[n];const auto& t=Tools[id];const RECT r=Tile(n);
        Fill(dc,r,State.Selection==id?Select:Raised);
        RECT thumb{r.left+4,r.top+4,r.right-4,r.top+117};
        Thumbnail(dc,thumb,id);
        Edge(dc,r,State.Selection==id?Accent:(State.Hover==static_cast<int>(n)?Quiet:Border));
        TextAt(dc,{r.left+12,r.top+122,r.right-7,r.top+147},t.Title,State.Bold,State.Present[id]?Text:Quiet);
        TextAt(dc,{r.left+12,r.top+145,r.right-7,r.bottom-3},t.Format,State.DetailFont,Quiet);
    }
    Fill(dc,{0,553,Width,Height},Raised);Fill(dc,{0,553,Width,554},Border);
    TextAt(dc,{17,562,220,590},L"Папка проекта",State.Normal,Text);
    Fill(dc,{247,562,1067,590},Background);Edge(dc,{247,562,1067,590},Border);
    TextAt(dc,{257,562,1059,590},State.Project.native(),State.Normal,Quiet);
    if(State.Selection<Tools.size())
    {
        const auto& t=Tools[State.Selection];
        TextAt(dc,{17,598,226,630},t.Title,State.Bold,Text);
        TextAt(dc,{248,598,1061,630},State.Present[State.Selection]?t.Hint:L"Этот модуль отсутствует в папке SDK.",State.Normal,Quiet);
    }
    TextAt(dc,{17,640,660,677},L"Ctrl+F  Поиск    ·    Стрелки  Выбор    ·    Enter  Открыть",State.DetailFont,Quiet);
    SetMapMode(dc,MM_TEXT);BitBlt(target,0,0,cr.right,cr.bottom,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);EndPaint(wnd,&ps);
}

bool HasModule(std::size_t id)
{
    if(id>=Tools.size())return false;
    const auto f=State.Root/Tools[id].Dll;
    const auto attr=GetFileAttributesW(f.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && (attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))==0;
}
void Refresh()
{
    State.Visible=Filter(Categories[State.CategoryIndex],[&]{
        std::array<wchar_t,129> q{};GetWindowTextW(State.Search,q.data(),static_cast<int>(q.size()));return std::wstring(q.data());
    }());
    State.Selection=KeepSelection(State.Visible,State.Selection);
    for(std::size_t i=0;i<Tools.size();++i)State.Present[i]=HasModule(i);
    EnableWindow(State.Open,State.Selection<Tools.size()&&State.Present[State.Selection]);
    InvalidateRect(State.View,nullptr,FALSE);
}
void OpenSelection()
{
    if(!HasModule(State.Selection))return;
    State.Result=static_cast<int>(State.Selection);DestroyWindow(State.Window);
}
void FontSetup()
{
    for(auto font:{State.Normal,State.DetailFont,State.Bold,State.Heading})if(font)DeleteObject(font);
    auto make=[](int size,int weight){return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");};
    State.Normal=make(15,400);State.DetailFont=make(12,400);State.Bold=make(15,600);State.Heading=make(24,600);
}
void SizeControls()
{
    const auto old=State.ControlFont;
    State.ControlFont=CreateFontW(-Px(15),0,0,0,400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    for(auto ctrl:{State.Search,State.Open,State.Cancel})
        SendMessageW(ctrl,WM_SETFONT,reinterpret_cast<WPARAM>(State.ControlFont),TRUE);
    if(old)DeleteObject(old);
    MoveWindow(State.View,0,0,Px(Width),Px(Height),TRUE);
    SetWindowPos(State.View,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    MoveWindow(State.Search,Px(247),Px(57),Px(820),Px(30),TRUE);
    MoveWindow(State.Open,Px(838),Px(641),Px(111),Px(34),TRUE);
    MoveWindow(State.Cancel,Px(957),Px(641),Px(111),Px(34),TRUE);
}
LRESULT CALLBACK ViewProc(HWND wnd,UINT msg,WPARAM key,LPARAM data)
{
    if(msg==WM_PAINT){DrawView(wnd);return 0;}
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK||msg==WM_MOUSEMOVE)
    {
        const POINT p{Logical(GET_X_LPARAM(data)),Logical(GET_Y_LPARAM(data))};
        int tile=-1;
        for(std::size_t i=0;i<State.Visible.size();++i)
        {
            const auto r=Tile(i);if(PtInRect(&r,p)){tile=static_cast<int>(i);break;}
        }
        if(msg==WM_MOUSEMOVE)
        {
            if(State.Hover!=tile){State.Hover=tile;InvalidateRect(wnd,nullptr,FALSE);}
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,wnd,0};TrackMouseEvent(&t);
            return 0;
        }
        SetFocus(wnd);
        if (msg == WM_LBUTTONDOWN && p.x >= 670 && p.x < 821 && p.y >= 641 && p.y < 675)
        {
            CreateProject();
            return 0;
        }
        if (p.x >= 16 && p.x < 222 && p.y >= 406 && p.y < 542)
        {
            const int Row = (p.y - 406) / 34;
            if (Row <= int(State.Recent.size()))
            {
                State.Project = Row ? State.Recent[Row - 1] : State.Root;
                Refresh();
            }
            return 0;
        }
        for(std::size_t i=0;i<Categories.size();++i)
        {
            const auto r=CategoryRow(i);
            if(PtInRect(&r,p)){State.CategoryIndex=i;Refresh();return 0;}
        }
        if(tile>=0)
        {
            State.Selection=State.Visible[static_cast<std::size_t>(tile)];
            Refresh();
            if(msg==WM_LBUTTONDBLCLK)OpenSelection();
        }
        return 0;
    }
    if(msg==WM_MOUSELEAVE){State.Hover=-1;InvalidateRect(wnd,nullptr,FALSE);return 0;}
    if(msg==WM_KEYDOWN)
    {
        int step=0;
        if(key==VK_LEFT)step=-1; else if(key==VK_RIGHT)step=1; else if(key==VK_UP)step=-3; else if(key==VK_DOWN)step=3;
        if(step){State.Selection=StepSelection(State.Visible,State.Selection,step);Refresh();return 0;}
    }
    return DefWindowProcW(wnd,msg,key,data);
}
LRESULT CALLBACK MainProc(HWND wnd,UINT msg,WPARAM w,LPARAM l)
{
    switch(msg)
    {
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        if(reinterpret_cast<HWND>(l)==State.Search){
            const auto dc=reinterpret_cast<HDC>(w);SetTextColor(dc,Text);SetBkColor(dc,Background);
            return reinterpret_cast<LRESULT>(State.EditBackground);
        }
        break;
    case WM_COMMAND:
        if(LOWORD(w)==SearchId && HIWORD(w)==EN_CHANGE && State.View&&State.Open)Refresh();
        if(LOWORD(w)==IDOK && HIWORD(w)==BN_CLICKED)OpenSelection();
        if(LOWORD(w)==IDCANCEL && HIWORD(w)==BN_CLICKED)DestroyWindow(wnd);
        return 0;
    case WM_DRAWITEM:
    {
        const auto& p=*reinterpret_cast<const DRAWITEMSTRUCT*>(l);
        if(p.CtlID!=IDOK && p.CtlID!=IDCANCEL)break;
        const bool disabled=(p.itemState&ODS_DISABLED)!=0, active=p.CtlID==IDOK&&!disabled;
        Fill(p.hDC,p.rcItem,active?((p.itemState&ODS_SELECTED)?RGB(26,79,179):Accent):Raised);
        Edge(p.hDC,p.rcItem,active?Accent:Border);
        TextAt(p.hDC,p.rcItem,active||p.CtlID==IDOK?L"Открыть":L"Отмена",reinterpret_cast<HFONT>(SendMessageW(p.hwndItem,WM_GETFONT,0,0)),disabled?Quiet:Text,DT_CENTER);
        if(p.itemState&ODS_FOCUS){RECT r=p.rcItem;InflateRect(&r,-3,-3);DrawFocusRect(p.hDC,&r);}
        return TRUE;
    }
    case WM_DPICHANGED:
    {
        const auto& r=*reinterpret_cast<const RECT*>(l);
        MONITORINFO m{sizeof(m),{},{},0};GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&m);
        State.Dpi=static_cast<UINT>(std::max(64,std::min({static_cast<int>(LOWORD(w)),static_cast<int>((m.rcWork.right-m.rcWork.left-24)*96/Width),static_cast<int>((m.rcWork.bottom-m.rcWork.top-55)*96/Height)})));
        RECT fit{0,0,Px(Width),Px(Height)};
        AdjustWindowRectExForDpi(&fit,static_cast<DWORD>(GetWindowLongPtrW(wnd,GWL_STYLE)),FALSE,WS_EX_CONTROLPARENT,State.Dpi);
        SetWindowPos(wnd,nullptr,r.left,r.top,fit.right-fit.left,fit.bottom-fit.top,SWP_NOZORDER|SWP_NOACTIVATE);
        SizeControls();
        return 0;
    }
    case WM_CLOSE:DestroyWindow(wnd);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(wnd,msg,w,l);
}
int ErrorDialog(std::wstring text)
{
    MessageBoxW(nullptr,text.c_str(),L"NetAnomaly Studio",MB_OK|MB_ICONERROR);
    return 1;
}

int RunTool(std::size_t i, const wchar_t* args)
{
    if(!HasModule(i))return ErrorDialog(L"В выбранной папке нет модуля редактора.");
    if(!SetCurrentDirectoryW(State.Project.c_str()))return ErrorDialog(L"Папка SDK недоступна.");
    if (State.Project != State.Root)
    {
        std::error_code Error;
        fs::last_write_time(State.Project, fs::file_time_type::clock::now(), Error);
    }
    const auto dll=State.Root/Tools[i].Dll;
    HMODULE mod=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!mod)
    {
        const auto code=GetLastError();
        return ErrorDialog(L"Не удалось загрузить "+dll.filename().wstring()+L" ("+std::to_wstring(code)+L"). Проверьте комплект DLL SDK.");
    }
    using Run=int(WINAPI*)(char*);
    const auto proc=GetProcAddress(mod,"RunEditor");
    if(!proc)return ErrorDialog(L"Модуль не экспортирует совместимую точку входа RunEditor.");
    static_assert(sizeof(proc)==sizeof(Run));
    Run entry=nullptr;
    // The exported module ABI is the existing RunEditor(char*) contract.
    std::memcpy(&entry,&proc,sizeof(entry));
    const auto n=WideCharToMultiByte(CP_ACP,0,args,-1,nullptr,0,nullptr,nullptr);
    if(n<=0)return ErrorDialog(L"Не удалось обработать параметры запуска.");
    std::string native(static_cast<std::size_t>(n),'\0');
    if(!WideCharToMultiByte(CP_ACP,0,args,-1,native.data(),n,nullptr,nullptr))return ErrorDialog(L"Не удалось обработать параметры запуска.");
    // Do not unload: the SDK modules retain process-lifetime callbacks.
    return entry(native.data());
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,wchar_t* args,int show)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    State.Dpi=GetDpiForSystem();
    wchar_t exe[32768]{};
    const DWORD size=GetModuleFileNameW(nullptr,exe,static_cast<DWORD>(std::size(exe)));
    if(!size||size==std::size(exe))return ErrorDialog(L"Не удалось определить путь к SDK.");
    State.Root=fs::path(exe).parent_path();
    State.Project=State.Root;
    LoadProjects();
    WNDCLASSW cls{};cls.hInstance=instance;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.lpfnWndProc=MainProc;cls.lpszClassName=L"NetAnomaly.UnifiedProjectBrowser";
    if(!RegisterClassW(&cls))return 1;
    cls.style=CS_DBLCLKS;cls.lpfnWndProc=ViewProc;cls.lpszClassName=L"NetAnomaly.ProjectBrowserView";
    if(!RegisterClassW(&cls))return 1;
    constexpr DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    State.Dpi=static_cast<UINT>(std::max(64,std::min({static_cast<int>(State.Dpi),static_cast<int>((work.right-work.left-24)*96/Width),static_cast<int>((work.bottom-work.top-55)*96/Height)})));
    RECT bounds{0,0,Px(Width),Px(Height)};AdjustWindowRectExForDpi(&bounds,style,FALSE,WS_EX_CONTROLPARENT,State.Dpi);
    const int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
    State.Window=CreateWindowExW(WS_EX_CONTROLPARENT,L"NetAnomaly.UnifiedProjectBrowser",L"NetAnomaly Studio",style,
        work.left+std::max<LONG>(0,(work.right-work.left-width)/2),work.top+std::max<LONG>(0,(work.bottom-work.top-height)/2),
        width,height,nullptr,nullptr,instance,nullptr);
    if(!State.Window)return 1;
    BOOL dark=TRUE;DwmSetWindowAttribute(State.Window,20,&dark,sizeof(dark));
    FontSetup();State.EditBackground=CreateSolidBrush(Background);
    State.View=CreateWindowW(L"NetAnomaly.ProjectBrowserView",L"Инструменты SDK",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_CLIPSIBLINGS,
        0,0,0,0,State.Window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(ViewId)),instance,nullptr);
    State.Search=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
        0,0,0,0,State.Window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(SearchId)),instance,nullptr);
    State.Open=CreateWindowW(L"BUTTON",L"Открыть",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
        0,0,0,0,State.Window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)),instance,nullptr);
    State.Cancel=CreateWindowW(L"BUTTON",L"Отмена",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
        0,0,0,0,State.Window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)),instance,nullptr);
    if(!State.View||!State.Search||!State.Open||!State.Cancel)return 1;
    SendMessageW(State.Search,EM_LIMITTEXT,128,0);
    SendMessageW(State.Search,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Поиск инструментов…"));
    SizeControls();Refresh();ShowWindow(State.Window,show);SetFocus(State.View);
    MSG m{};BOOL result=0;
    while((result=GetMessageW(&m,nullptr,0,0))>0)
    {
        if(m.message==WM_KEYDOWN)
        {
            if(m.wParam==VK_ESCAPE){DestroyWindow(State.Window);continue;}
            if(m.wParam==VK_RETURN && m.hwnd!=State.Cancel){OpenSelection();continue;}
            if(m.wParam=='F'&&(GetKeyState(VK_CONTROL)&0x8000)){
                SetFocus(State.Search);SendMessageW(State.Search,EM_SETSEL,0,-1);continue;
            }
        }
        if(m.message==WM_KEYDOWN&&m.wParam==VK_TAB&&IsDialogMessageW(State.Window,&m))continue;
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    for(auto font:{State.Normal,State.DetailFont,State.Bold,State.Heading,State.ControlFont})if(font)DeleteObject(font);
    if(State.EditBackground)DeleteObject(State.EditBackground);
    if(result<0)return 1;
    return State.Result<0?0:RunTool(static_cast<std::size_t>(State.Result),args);
}
