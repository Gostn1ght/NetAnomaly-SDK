#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <algorithm>
#include <cstdlib>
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
constexpr COLORREF Background = RGB(36,36,36), Raised = RGB(46,46,46), Panel = RGB(59,59,59);
constexpr COLORREF Border = RGB(42,42,42), Text = RGB(234,234,234), Quiet = RGB(165,165,165);
constexpr COLORREF Accent = RGB(247,194,108), Select = RGB(87,70,47);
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
    std::size_t Offset = 0;
    int Result = -1;
    std::vector<std::size_t> Visible = Filter(Category::All, L"");
    std::array<bool,Tools.size()> Present{};
};
App State;
bool English = false;
const wchar_t* Tr(const wchar_t* Russian, const wchar_t* EnglishText)
{
    return English ? EnglishText : Russian;
}
constexpr std::array<const wchar_t*,5> Titles{L"Level Editor",L"Models and Animation",L"Terrain",L"Materials",L"Particles"};
constexpr std::array<const wchar_t*,5> Hints{L"Scenes, spawns and lighting",L"Meshes, skeletons and clips",L"Surface layers and brushes",L"Shaders and materials",L"Emitters and effects"};
constexpr std::array<const wchar_t*,4> Groups{L"All editors",L"World",L"Characters",L"Visuals"};
constexpr std::array<const wchar_t*,4> Descriptions{L"Scenes and assets",L"Levels and terrain",L"Meshes and skeletons",L"Materials and effects"};

void LoadProjects()
{
    State.Offset = 0;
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

bool CheckProfile(const fs::path& Source)
{
	std::error_code Error;
	for (const auto* Name : {L"fs.ltx", L"ActorEditorLevel.cform", L"gamedata/shaders.xr", L"gamedata/gamemtl.xr", L"gamedata/particles.xr", L"rawdata", L"gamedata/configs", L"gamedata/textures"})
	{
		const auto Item = Source / Name;
		if (Item.has_extension() ? fs::is_regular_file(Item, Error) : fs::is_directory(Item, Error))
		{
			continue;
		}
		const auto Message = Tr(L"Не найден ресурс редактора. Выберите «Импорт профиля».\n", L"Missing editor resource. Choose Import profile.\n") + Item.wstring();
		MessageBoxW(State.Window, Message.c_str(), L"NetAnomaly Studio", MB_ICONWARNING);
		return false;
	}
	return true;
}

void CreateProject(fs::path Source)
{
	if (!CheckProfile(Source))
	{
		return;
	}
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
                fs::copy(Source / Folder, Path / Folder, fs::copy_options::recursive | fs::copy_options::skip_symlinks, Error);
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
            fs::copy_file(Source / L"ActorEditorLevel.cform", Path / L"ActorEditorLevel.cform", Error);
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
    MessageBoxW(State.Window, Tr(L"Не удалось создать проект. Проверьте папку данных и свободное место.", L"Could not create project. Check source data and available space."), L"NetAnomaly Studio", MB_ICONERROR);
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
void DrawToolIcon(HDC DC, int X, int Y, std::size_t Index)
{
	auto Line = [&](int A, int B, int C, int D)
	{
		Segment(DC, X+A, Y+B, X+C, Y+D, Accent, 2);
	};
	auto Diamond = [&](int V)
	{
		Line(-12,V,0,V-6);
		Line(0,V-6,12,V);
		Line(12,V,0,V+6);
		Line(0,V+6,-12,V);
	};
	switch (Index)
	{
	case 0:
		Diamond(-5);
		for (int V : {0, 5})
		{
			Line(-12,V,0,V+6);
			Line(0,V+6,12,V);
		}
		break;
	case 1:
		Diamond(-6);
		for (int A : {-12, 0, 12})
		{
			Line(A, A ? -6 : 0, A, A ? 6 : 12);
		}
		Line(-12,6,0,12);
		Line(0,12,12,6);
		break;
	case 2:
		Line(-13,9,-3,-10);
		Line(-3,-10,8,9);
		Line(-13,9,14,9);
		Line(14,9,7,-4);
		Line(7,-4,3,1);
		Line(-7,-2,1,-2);
		break;
	case 3:
		for (int A : {-11, 2})
		{
			for (int B : {-11, 2})
			{
				RECT Cell{X+A,Y+B,X+A+9,Y+B+9};
				if (A == B)
				{
					Fill(DC,Cell,Accent);
				}
				else
				{
					Edge(DC,Cell,Accent);
				}
			}
		}
		break;
	case 4:
		for (int A : {-8, 8})
		{
			for (int B : {-8, 8})
			{
				Line(A/3,B/3,A,B);
				Fill(DC,{X+A-2,Y+B-2,X+A+3,Y+B+3},Accent);
			}
		}
		Line(0,-12,0,12);
		Line(-12,0,12,0);
		break;
	}
}

RECT Tile(std::size_t n)
{
    const int x=247+static_cast<int>(n%2)*411,y=129+static_cast<int>(n/2)*78;
    return RECT{x,y,x+400,y+67};
}
RECT CategoryRow(std::size_t n)
{
    const int y=121+static_cast<int>(n)*62;
    return RECT{16,y,222,y+54};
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
    Fill(dc,{0,0,Width,43},Background);
    DrawToolIcon(dc,28,21,0);
    TextAt(dc,{52,0,255,43},L"NetAnomaly Studio",State.Heading,Text);
    TextAt(dc,{258,0,470,43},L"LOST ZONE   /   000112",State.DetailFont,Quiet);
    Fill(dc,{948,7,1004,36},English?Panel:Select);
    Fill(dc,{1006,7,1066,36},English?Select:Panel);
    TextAt(dc,{948,7,1004,36},L"RU",State.Bold,English?Quiet:Accent,DT_CENTER);
    TextAt(dc,{1006,7,1066,36},L"EN",State.Bold,English?Accent:Quiet,DT_CENTER);
    Fill(dc,{238,51,1090,545},Panel);
    Fill(dc,{0,43,Width,44},Border);
    Fill(dc,{9,51,232,545},Panel);
    TextAt(dc,{20,63,220,110},Tr(L"Категории", L"Categories"),State.Heading,Text);
    Segment(dc,19,111,223,111,Border);
    for(std::size_t i=0;i<Categories.size();++i)
    {
        RECT row=CategoryRow(i);
        Fill(dc,row,State.CategoryIndex==i?Select:Panel);
        if(State.CategoryIndex==i)Fill(dc,{row.left,row.top,row.left+3,row.bottom},Accent);
        TextAt(dc,{row.left+13,row.top+3,row.right-4,row.top+29},English?Groups[i]:Labels[i],State.Bold,Text);
        TextAt(dc,{row.left+13,row.top+29,row.right-4,row.bottom-3},English?Descriptions[i]:Detail[i],State.DetailFont,Quiet);
    }
    TextAt(dc,{17,372,222,404},Tr(L"Недавние проекты", L"Recent projects"),State.Bold,Quiet);
    for (int Row = 0; Row < 4 && Row + State.Offset <= State.Recent.size(); ++Row)
    {
        const auto& Path = Row ? State.Recent[State.Offset + Row-1] : State.Root;
        int Y = 406 + Row*34;
        if (State.Project == Path)
        {
            Fill(dc,{16,Y,222,Y+32},Select);
        }
        Segment(dc,23,Y+12,29,Y+12,Accent);
        Segment(dc,29,Y+12,32,Y+15,Accent);
        Segment(dc,32,Y+15,39,Y+15,Accent);
        Segment(dc,39,Y+15,39,Y+23,Accent);
        Segment(dc,39,Y+23,23,Y+23,Accent);
        Segment(dc,23,Y+23,23,Y+12,Accent);
        TextAt(dc,{48,Y,220,Y+32},Row ? Path.filename().native() : Tr(L"Базовый комплект", L"Base workspace"),State.Normal,Text);
    }
    TextAt(dc,{252,63,610,110},Tr(L"Редакторы",L"Editors"),State.Heading,Text);
    Fill(dc,{673,70,1067,102},Background);
    Segment(dc,684,82,688,78,Quiet,2);
    Segment(dc,688,78,694,78,Quiet,2);
    Segment(dc,694,78,698,82,Quiet,2);
    Segment(dc,698,82,698,88,Quiet,2);
    Segment(dc,698,88,694,92,Quiet,2);
    Segment(dc,694,92,688,92,Quiet,2);
    Segment(dc,688,92,684,88,Quiet,2);
    Segment(dc,684,88,684,82,Quiet,2);
    Segment(dc,696,90,702,96,Quiet,2);
    TextAt(dc,{998,71,1056,101},L"Ctrl+F",State.DetailFont,Quiet,DT_RIGHT);
    Segment(dc,248,111,1067,111,Border);
    if(State.Visible.empty())
        TextAt(dc,{248,164,1068,216},Tr(L"Ничего не найдено. Измените запрос или категорию.", L"No matches. Change search or category."),State.Normal,Quiet,DT_CENTER);
    for(std::size_t n=0;n<State.Visible.size();++n)
    {
        const auto id=State.Visible[n];const auto& t=Tools[id];const RECT r=Tile(n);
        Fill(dc,r,State.Selection==id?Select:State.Hover==static_cast<int>(n)?RGB(69,69,69):Raised);
        if (State.Selection == id)
        {
            Fill(dc,{r.left,r.top,r.left+3,r.bottom},Accent);
        }
        DrawToolIcon(dc,r.left+28,r.top+33,id);
        TextAt(dc,{r.left+54,r.top+6,r.right-30,r.top+33},English?Titles[id]:t.Title,State.Bold,State.Present[id]?Text:Quiet);
        TextAt(dc,{r.left+54,r.top+32,r.right-26,r.bottom-6},English?Hints[id]:t.Hint,State.DetailFont,Quiet);
        TextAt(dc,{r.right-27,r.top,r.right-8,r.bottom},L"›",State.Heading,Quiet);
    }
    Segment(dc,249,395,1065,395,Border);
    TextAt(dc,{250,405,1050,436},Tr(L"Ресурсы проекта",L"Project resources"),State.Bold,Text);
    const wchar_t* Paths[] = {L"rawdata\\levels",L"rawdata\\objects",L"gamedata\\textures",L"gamedata\\particles.xr"};
    for (int I = 0; I < 4; ++I)
    {
        const int X = 249 + (I % 2)*411;
        const int Y = 441 + (I / 2)*42;
        std::error_code Error;
        const bool Available = fs::exists(State.Project/Paths[I],Error);
        Fill(dc,{X,Y,X+400,Y+36},Raised);
        Fill(dc,{X+14,Y+15,X+20,Y+21},Available ? Accent : Quiet);
        TextAt(dc,{X+32,Y,X+393,Y+36},Paths[I],State.Normal,Available ? Text : Quiet);
    }
    Fill(dc,{0,553,Width,Height},Raised);Fill(dc,{0,553,Width,554},Border);
    TextAt(dc,{17,562,220,590},Tr(L"Папка проекта", L"Project folder"),State.Normal,Text);
    Fill(dc,{247,562,1067,590},Background);Edge(dc,{247,562,1067,590},Border);
    TextAt(dc,{257,562,1059,590},State.Project.native(),State.Normal,Quiet);
    if(State.Selection<Tools.size())
    {
        const auto& t=Tools[State.Selection];
        TextAt(dc,{17,598,226,630},English?Titles[State.Selection]:t.Title,State.Bold,Text);
        TextAt(dc,{248,598,1061,630},State.Present[State.Selection]?(English?Hints[State.Selection]:t.Hint):Tr(L"Этот модуль отсутствует в папке SDK.", L"Module missing in the SDK folder."),State.Normal,Quiet);
    }
    Fill(dc,{670,641,821,675},Panel);
    TextAt(dc,{670,641,821,675},Tr(L"+ Создать проект", L"+ Create project"),State.Normal,Text,DT_CENTER);
	Fill(dc,{498,641,659,675},Panel);
	TextAt(dc,{498,641,659,675},Tr(L"Импорт профиля", L"Import profile"),State.Normal,Accent,DT_CENTER);
    TextAt(dc,{17,640,488,677},Tr(L"Ctrl+F  Поиск    ·    Стрелки  Выбор    ·    Enter  Открыть", L"Ctrl+F  Search    ·    Arrows  Select    ·    Enter  Open"),State.DetailFont,Quiet);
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
void ImportProfile()
{
	wchar_t File[32768]{};
	OPENFILENAMEW Dialog{};
	Dialog.lStructSize = sizeof(Dialog);
	Dialog.hwndOwner = State.Window;
	Dialog.lpstrFile = File;
	Dialog.nMaxFile = static_cast<DWORD>(std::size(File));
	Dialog.lpstrFilter = L"SDK (fs.ltx)\0fs.ltx\0\0";
	Dialog.lpstrTitle = Tr(L"Копировать ресурсы SDK в новый проект", L"Copy SDK resources into a new project");
	Dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
	if (GetOpenFileNameW(&Dialog))
	{
		CreateProject(fs::path(File).parent_path());
	}
}

void OpenSelection()
{
    if(!HasModule(State.Selection))return;
	if (!CheckProfile(State.Project))
	{
		return;
	}
	const auto Settings = State.Root / L"Studio.ini";
	WritePrivateProfileStringW(L"Studio", L"Project", State.Project == State.Root ? L"" : State.Project.filename().c_str(), Settings.c_str());
	WritePrivateProfileStringW(L"Studio", L"Tool", std::to_wstring(State.Selection).c_str(), Settings.c_str());
    State.Result=static_cast<int>(State.Selection);DestroyWindow(State.Window);
}
void FontSetup()
{
    for(auto font:{State.Normal,State.DetailFont,State.Bold,State.Heading})if(font)DeleteObject(font);
    auto make=[](int size,int weight){return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");};
    State.Normal=make(14,400);State.DetailFont=make(13,400);State.Bold=make(14,500);State.Heading=make(18,500);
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
    MoveWindow(State.Search,Px(710),Px(76),Px(282),Px(23),TRUE);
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
        if (p.y >= 7 && p.y < 36 && p.x >= 948 && p.x < 1066)
        {
            English = p.x >= 1005;
            WritePrivateProfileStringW(L"Studio", L"English", English ? L"1" : L"0", (State.Root/L"Studio.ini").c_str());
            SetWindowTextW(State.Open, Tr(L"Открыть", L"Open"));
            SetWindowTextW(State.Cancel, Tr(L"Отмена", L"Cancel"));
            SendMessageW(State.Search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(Tr(L"Поиск инструментов…", L"Search editors...")));
            RedrawWindow(State.Window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
            return 0;
        }
		if (msg == WM_LBUTTONDOWN && p.x >= 498 && p.x < 659 && p.y >= 641 && p.y < 675)
		{
			ImportProfile();
			return 0;
		}
        if (msg == WM_LBUTTONDOWN && p.x >= 670 && p.x < 821 && p.y >= 641 && p.y < 675)
        {
            CreateProject(State.Project);
            return 0;
        }
        if (p.x >= 16 && p.x < 222 && p.y >= 406 && p.y < 542)
        {
            const int Row = (p.y - 406) / 34;
            if (!Row || Row + State.Offset <= State.Recent.size())
            {
                State.Project = Row ? State.Recent[State.Offset + Row - 1] : State.Root;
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
        if(key==VK_LEFT)step=-1; else if(key==VK_RIGHT)step=1; else if(key==VK_UP)step=-2; else if(key==VK_DOWN)step=2;
        if(step){State.Selection=StepSelection(State.Visible,State.Selection,step);Refresh();return 0;}
    }
    return DefWindowProcW(wnd,msg,key,data);
}
LRESULT CALLBACK MainProc(HWND wnd,UINT msg,WPARAM w,LPARAM l)
{
    switch(msg)
    {
    case WM_MOUSEWHEEL:
        if (State.Recent.size() > 3)
        {
            if (GET_WHEEL_DELTA_WPARAM(w) < 0 && State.Offset + 3 < State.Recent.size())
            {
                ++State.Offset;
            }
            else if (GET_WHEEL_DELTA_WPARAM(w) > 0 && State.Offset)
            {
                --State.Offset;
            }
            InvalidateRect(State.View, nullptr, FALSE);
        }
        return 0;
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
        Fill(p.hDC,p.rcItem,active?((p.itemState&ODS_SELECTED)?RGB(186,133,62):Accent):Raised);
        Edge(p.hDC,p.rcItem,active?Accent:Border);
        TextAt(p.hDC,p.rcItem,active||p.CtlID==IDOK?Tr(L"Открыть", L"Open"):Tr(L"Отмена", L"Cancel"),reinterpret_cast<HFONT>(SendMessageW(p.hwndItem,WM_GETFONT,0,0)),disabled?Quiet:(active?Background:Text),DT_CENTER);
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
    if(!HasModule(i))return ErrorDialog(Tr(L"В выбранной папке нет модуля редактора.", L"Editor module not found."));
    if(!SetCurrentDirectoryW(State.Project.c_str()))return ErrorDialog(Tr(L"Папка SDK недоступна.", L"SDK folder unavailable."));
    if (State.Project != State.Root)
    {
        std::error_code Error;
        fs::last_write_time(State.Project, fs::file_time_type::clock::now(), Error);
    }
    // A normal Hub selection enters the common host. Preserve explicit SDK automation arguments.
    const bool Unified = !args || !*args;
    std::wstring SessionCommand;
    if (Unified)
    {
        SessionCommand = L"-studio-session " + std::to_wstring(i);
        args = SessionCommand.c_str();
        i = 0;
    }
    const auto dll=State.Root/Tools[i].Dll;
    _putenv_s("NETANOMALY_LANGUAGE", English ? "EN" : "RU");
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
    English = GetPrivateProfileIntW(L"Studio", L"English", 0, (State.Root/L"Studio.ini").c_str()) != 0;
    LoadProjects();
	const auto Settings = State.Root / L"Studio.ini";
	wchar_t Last[256]{};
	GetPrivateProfileStringW(L"Studio", L"Project", L"", Last, 256, Settings.c_str());
	for (const auto& Project : State.Recent)
	{
		if (Project.filename() == Last)
		{
			State.Project = Project;
		}
	}
	State.Selection = GetPrivateProfileIntW(L"Studio", L"Tool", 0, Settings.c_str());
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
    State.Search=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
        0,0,0,0,State.Window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(SearchId)),instance,nullptr);
    State.Open=CreateWindowW(L"BUTTON",Tr(L"Открыть", L"Open"),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
        0,0,0,0,State.Window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)),instance,nullptr);
    State.Cancel=CreateWindowW(L"BUTTON",Tr(L"Отмена", L"Cancel"),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
        0,0,0,0,State.Window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)),instance,nullptr);
    if(!State.View||!State.Search||!State.Open||!State.Cancel)return 1;
    SendMessageW(State.Search,EM_LIMITTEXT,128,0);
    SendMessageW(State.Search,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(Tr(L"Поиск инструментов…", L"Search editors...")));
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
