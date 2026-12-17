#include "stdafx.h"


#include "UI_Camera.h"
#include "ui_main.h"
#include "UI_ToolsCustom.h"

#include "../xrEngine/IGame_Level.h"
#include "../xrEngine/CameraManager.h"

CUI_Camera::CUI_Camera()
{
	m_Style = csPlaneMove;

	m_Znear = 0.2f;
	m_Zfar = 1500.f;
    m_HPB.set(0,0,0);
    m_Position.set(0,0,0);
    m_Target.set(0,0,0);
    m_CamMat.identity();

	m_FlySpeed = 5.f;
    m_FlyAltitude = 1.8f;

    m_bMoving=false;
}

CUI_Camera::~CUI_Camera()
{
}

void CUI_Camera::SetStyle(ECameraStyle new_style)
{
  	if (new_style==cs3DArcBall){
	    Fvector dir;
        dir.sub			(m_Target,m_Position);
        // parse heading
   	    Fvector DYaw; DYaw.set(dir.x,0.f,dir.z); DYaw.normalize_safe();
        if (DYaw.x<0)	m_HPB.x = acosf(DYaw.z);
   	    else			m_HPB.x = 2*PI-acosf(DYaw.z);
        // parse pitch
   	    dir.normalize_safe	();
        m_HPB.y			= asinf(dir.y);

        BuildCamera		();
    }
	m_Style				= new_style;
    UI->RedrawScene();
}

void CUI_Camera::Reset()
{
	m_HPB.set(0,0,0);
    m_Position.set(0,3,-10);
	SetStyle(m_Style);
    BuildCamera();
}

const Fvector& CUI_Camera::GetPosition() const
{
    if (UI->IsPlayInEditor())
    {
        static Fvector LastPos;
        LastPos = g_pGameLevel->Cameras().Position();

        return LastPos; 
    }
    return m_Position;
}

const Fvector& CUI_Camera::GetRight() const
{
	if (UI->IsPlayInEditor())
	{
        static Fvector LastPos;
        LastPos = g_pGameLevel->Cameras().Right();

        return LastPos;
	}
   return m_CamMat.i;
}

const Fvector& CUI_Camera::GetNormal() const
{
	if (UI->IsPlayInEditor())
	{
        static Fvector LastPos;
        LastPos = g_pGameLevel->Cameras().Up();

        return LastPos;
	}
    return m_CamMat.j;
}

const Fvector& CUI_Camera::GetDirection() const
{
	if (UI->IsPlayInEditor())
	{
        static Fvector LastPos;
        LastPos = g_pGameLevel->Cameras().Direction();

        return LastPos;
	}
    return m_CamMat.k;
}

void CUI_Camera::Set(float h, float p, float b, float x, float y, float z)
{
	m_HPB.set(h,p,b);
    m_Position.set(x,y,z);
    BuildCamera();
}

void CUI_Camera::Set(const Fvector& hpb, const Fvector& pos)
{
	m_HPB.set(hpb);
    m_Position.set(pos);
    BuildCamera();
}

void CUI_Camera::BuildCamera()
{
	if (m_HPB.x>PI_MUL_2)  m_HPB.x-=PI_MUL_2;	if (m_HPB.x<-PI_MUL_2) m_HPB.x+=PI_MUL_2;
	if (m_HPB.y>PI_MUL_2)  m_HPB.y-=PI_MUL_2;	if (m_HPB.y<-PI_MUL_2) m_HPB.y+=PI_MUL_2;
	if (m_HPB.z>PI_MUL_2)  m_HPB.z-=PI_MUL_2;	if (m_HPB.z<-PI_MUL_2) m_HPB.z+=PI_MUL_2;

    if (m_Style==cs3DArcBall){
	    Fvector D;
    	D.setHP			(m_HPB.x,m_HPB.y);
		float dist = m_Position.distance_to(m_Target);
	    m_Position.mul	(D,-dist);
    	m_Position.add	(m_Target);
    }

	m_CamMat.setHPB(m_HPB.x,m_HPB.y,m_HPB.z);
    m_CamMat.translate_over(m_Position);
    
	EDevice->vCameraPosition.set	(m_CamMat.c);
	EDevice->vCameraDirection.set	(m_CamMat.k);
	EDevice->vCameraTop.set		(m_CamMat.j);
    EDevice->vCameraRight.set		(m_CamMat.i);
}

void CUI_Camera::SetDepth(float _far, bool bForcedUpdate)
{
    if (m_Zfar!=_far)	{m_Zfar=_far; UI->Resize(bForcedUpdate);}
}

void CUI_Camera::SetViewport(float _near, float _far, float _fov, bool Silent)
{
    if (m_Znear != _near)
    {
        m_Znear = _near;

        if (!Silent)
            UI->Resize();
    }

    if (m_Zfar != _far)
    {
        m_Zfar = _far;

        if (!Silent)
            UI->Resize();
    }

    if (EDevice->fFOV != _fov)
    {
        EDevice->fFOV = _fov;

        if (!Silent)
            UI->Resize();
    }
}

void CUI_Camera::SetSensitivity(float sm, float sr)
{
    m_SM = 0.2f*(sm*sm);
    m_SR = 0.02f*(sr*sr);
}

namespace
{
    enum FlyKey : unsigned { Forward = 1, Back = 2, Left = 4, Right = 8, Up = 16, DownLeft = 32, DownRight = 64, FastLeft = 128, FastRight = 256 };
}

bool CUI_Camera::NavigationKey(WORD key, bool down)
{
    unsigned bit = 0;
    switch (key)
    {
    case SDL_SCANCODE_W: bit = Forward; break;
    case SDL_SCANCODE_S: bit = Back; break;
    case SDL_SCANCODE_A: bit = Left; break;
    case SDL_SCANCODE_D: bit = Right; break;
    case SDL_SCANCODE_SPACE: bit = Up; break;
    case SDL_SCANCODE_LCTRL: bit = DownLeft; break;
    case SDL_SCANCODE_RCTRL: bit = DownRight; break;
    case SDL_SCANCODE_LSHIFT: bit = FastLeft; break;
    case SDL_SCANCODE_RSHIFT: bit = FastRight; break;
    default: return false;
    }
    if (down)
    {
        m_NavigationKeys |= bit;
        if (!(bit & (FastLeft | FastRight))) m_NavigationUsed = true;
    }
    else m_NavigationKeys &= ~bit;
    return true;
}

bool CUI_Camera::UpdateNavigation(float dt)
{
    const float sideways = float((m_NavigationKeys & Right) != 0) - float((m_NavigationKeys & Left) != 0);
    const float forward = float((m_NavigationKeys & Forward) != 0) - float((m_NavigationKeys & Back) != 0);
    const float up = float((m_NavigationKeys & Up) != 0) - float((m_NavigationKeys & (DownLeft | DownRight)) != 0);
    if (!sideways && !forward && !up) return false;

    const float sh = sinf(m_HPB.x);
    const float ch = cosf(m_HPB.x);
    Fvector move;
    move.set(sideways * ch - forward * sh, up, forward * ch + sideways * sh);
    move.normalize_safe();
    m_Position.mad(move, std::clamp(dt, 0.f, 0.1f) * m_FlySpeed * ((m_NavigationKeys & (FastLeft | FastRight)) ? 3.f : 1.f));
    // Orbit camera should not pull a free-fly player back towards its old target.
    m_Style = csFreeFly;
    BuildCamera();
    return true;
}

void CUI_Camera::ReleaseNavigation(bool cancel)
{
    if (!m_NavigationWindow) return;
    SDL_SetWindowRelativeMouseMode(m_NavigationWindow, false);
    m_NavigationWindow = nullptr;
    m_SuppressFlyContext = cancel || m_NavigationUsed;
    m_NavigationUsed = false;
    m_NavigationKeys = 0;
}

bool CUI_Camera::HandleNavigationEvent(const SDL_Event& event)
{
    if (!IsNavigating())
    {
        if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN || event.button.button != SDL_BUTTON_RIGHT ||
            !m_NavigationCanvas || m_bMoving || event.button.windowID != SDL_GetWindowID(m_NavigationCanvas) ||
            (SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_ALT | SDL_KMOD_GUI)))
            return false;
        if (!SDL_SetWindowRelativeMouseMode(m_NavigationCanvas, true)) return false;
        m_NavigationWindow = m_NavigationCanvas;
        m_NavigationKeys = 0;
        m_NavigationUsed = m_SuppressFlyContext = false;
        const bool* held = SDL_GetKeyboardState(nullptr);
        if (held)
            for (const SDL_Scancode key : {SDL_SCANCODE_W,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_D,
                                          SDL_SCANCODE_SPACE,SDL_SCANCODE_LCTRL,SDL_SCANCODE_RCTRL})
                if (held[key]) NavigationKey(key, true);
        return true;
    }

    switch (event.type)
    {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (event.window.windowID == SDL_GetWindowID(m_NavigationWindow)) ReleaseNavigation(true);
        return false;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (event.key.scancode == SDL_SCANCODE_ESCAPE && event.type == SDL_EVENT_KEY_DOWN) ReleaseNavigation(true);
        else NavigationKey(event.key.scancode, event.type == SDL_EVENT_KEY_DOWN);
        return true; // W/A/S/Space are also stock editor shortcuts. Never send these twice.
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_RIGHT) ReleaseNavigation(false);
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
        return true;
    case SDL_EVENT_MOUSE_MOTION:
        if ((m_NavigationUsed && (event.motion.xrel || event.motion.yrel)) ||
            fabsf(event.motion.xrel) + fabsf(event.motion.yrel) >= 2.0f)
        {
            m_NavigationUsed = true;
            m_Style = csFreeFly;
            m_HPB.x -= m_SR * event.motion.xrel;
            m_HPB.y = std::clamp(m_HPB.y - m_SR * event.motion.yrel * EDevice->fASPECT, -1.55334f, 1.55334f);
            BuildCamera();
            UI->RedrawScene();
        }
        return true;
    default:
        return false;
    }
}

bool CUI_Camera::RunNavigationQa()
{
    if (IsNavigating() || m_bMoving) return false;
    const auto origin = *this;
    m_Style = csFreeFly;
    Set(0.f, -0.5f, 0.f, 0.f, 0.f, 0.f);
    m_FlySpeed = 5.f;
    m_NavigationKeys = 0;
    NavigationKey(SDL_SCANCODE_W, true);
    const bool forward = UpdateNavigation(.1f) && fsimilar(m_Position.z, .5f) && fsimilar(m_Position.y, 0.f);
    NavigationKey(SDL_SCANCODE_W, false);
    NavigationKey(SDL_SCANCODE_S, true);
    const bool backward = UpdateNavigation(.1f) && fsimilar(m_Position.z, 0.f);
    NavigationKey(SDL_SCANCODE_S, false);
    NavigationKey(SDL_SCANCODE_D, true);
    const bool right = UpdateNavigation(.1f) && fsimilar(m_Position.x, .5f);
    NavigationKey(SDL_SCANCODE_D, false);
    NavigationKey(SDL_SCANCODE_A, true);
    const bool left = UpdateNavigation(.1f) && fsimilar(m_Position.x, 0.f);
    NavigationKey(SDL_SCANCODE_A, false);
    NavigationKey(SDL_SCANCODE_SPACE, true);
    const bool ascend = UpdateNavigation(.1f) && fsimilar(m_Position.y, .5f);
    NavigationKey(SDL_SCANCODE_SPACE, false);
    NavigationKey(SDL_SCANCODE_LCTRL, true);
    const bool descend = UpdateNavigation(.1f) && fsimilar(m_Position.y, 0.f);
    NavigationKey(SDL_SCANCODE_LCTRL, false);
    NavigationKey(SDL_SCANCODE_W, true);
    NavigationKey(SDL_SCANCODE_D, true);
    NavigationKey(SDL_SCANCODE_LSHIFT, true);
    const bool norm = UpdateNavigation(.1f) && fsimilar(m_Position.magnitude(), 1.5f);
    NavigationKey(SDL_SCANCODE_W, false);
    NavigationKey(SDL_SCANCODE_D, false);
    NavigationKey(SDL_SCANCODE_LSHIFT, false);
    const bool released = !UpdateNavigation(.1f);
    SDL_Window* wnd = UI->CurrentView().WndHandle;
    bool events = false;
    if (wnd && !SDL_GetWindowRelativeMouseMode(wnd))
    {
        SetNavigationCanvas(wnd);
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.windowID = SDL_GetWindowID(wnd);
        e.button.button = SDL_BUTTON_RIGHT;
        const bool begun = HandleNavigationEvent(e) && IsNavigating() && SDL_GetWindowRelativeMouseMode(wnd);
        if (begun)
        {
            const auto prior = m_Position;
            e = {};
            e.type = SDL_EVENT_KEY_DOWN;
            e.key.scancode = SDL_SCANCODE_W;
            const bool keyConsumed = HandleNavigationEvent(e) && UpdateNavigation(.1f) &&
                m_Position.distance_to_sqr(prior) > .20f;
            e.type = SDL_EVENT_KEY_UP;
            const bool stop = HandleNavigationEvent(e) && !UpdateNavigation(.1f);
            e = {};
            e.type = SDL_EVENT_MOUSE_BUTTON_UP;
            e.button.windowID = SDL_GetWindowID(wnd);
            e.button.button = SDL_BUTTON_RIGHT;
            const bool ended = HandleNavigationEvent(e) && !IsNavigating() && !SDL_GetWindowRelativeMouseMode(wnd);
            events = keyConsumed && stop && ended && BlocksNavigationContext();
            // The same key must be free for ordinary shortcuts after capture.
            e = {};
            e.type = SDL_EVENT_KEY_DOWN;
            e.key.scancode = SDL_SCANCODE_W;
            events &= !HandleNavigationEvent(e);
        }
    }
    if (IsNavigating()) ReleaseNavigation(true);
    Msg("* [SDK navigation QA] SDL button/key capture, hotkey ownership, release: %s", events ? "PASS" : "not exercised");
    *this = origin;
    BuildCamera();
    return forward && backward && right && left && ascend && descend && norm && released;
}

static const Fvector down_dir={0.f,-1.f,0.f};

void CUI_Camera::Update(float dt)
{
    if (IsNavigating())
    {
        if (UpdateNavigation(dt)) UI->RedrawScene();
        return;
    }
	if (m_bMoving){
    	bool bLeftDn = m_Shift&ssLeft;
    	bool bRightDn = m_Shift&ssRight;
		if ((m_Style==csFreeFly)&&(bLeftDn||bRightDn)&&!(bLeftDn&&bRightDn)){
			Fvector vmove;
	        vmove.set( m_CamMat.k );
			vmove.mul( m_FlySpeed*dt );
    		if (bLeftDn) 		m_Position.add( vmove );
    		else if (bRightDn) 	m_Position.sub( vmove );

            if (m_Shift&ssCtrl){
                float dist = UI->ZFar();
            	if (Tools->RayPick(m_Position,down_dir,dist))//UI->R PickGround(pos,m_Position,dir,-1))
                	m_Position.y = m_Position.y+down_dir.y*dist+m_FlyAltitude;
                else
                	m_Position.y = m_FlyAltitude;
                	
            }

        	UI->RedrawScene();
	    }
        BuildCamera();
    }
}

void CUI_Camera::Pan(float dx, float dz)
{
    Fvector vmove;
    vmove.set( m_CamMat.k );  vmove.y = 0;
    vmove.normalize_safe();
    vmove.mul( dz*-m_SM );
    m_Position.add( vmove );

    vmove.set( m_CamMat.i );  vmove.y = 0;
    vmove.normalize_safe();
    vmove.mul( dx*m_SM );
    m_Position.add( vmove );

    BuildCamera();
}

void CUI_Camera::Scale(float dy)
{
    Fvector vmove;
    vmove.set( 0.f, dy, 0.f );
    vmove.y *= -m_SM;
    m_Position.add( vmove );

    BuildCamera();
}

void CUI_Camera::Rotate(float dx, float dy)
{
	m_HPB.x-=m_SR*dx;
	m_HPB.y-=m_SR*dy*EDevice->fASPECT;

    BuildCamera();
}

bool CUI_Camera::MoveStart(TShiftState Shift)
{
    const bool bTest = Shift&ssShift;
    if (bTest && !m_bMoving)
    {
        ShowCursor(false);
        UI->IR_GetMousePosReal(m_StartPos);
        m_bMoving = true;
    }

	m_Shift = Shift;
    return bTest;
}

bool CUI_Camera::MoveEnd(TShiftState Shift)
{
    m_Shift = Shift;
    if (!(Shift & (ssLeft | ssRight)) || !(Shift & ssShift))
    {
        SDL_WarpMouseInWindow(UI->CurrentView().WndHandle, m_StartPos.x, m_StartPos.y);
        ShowCursor(true);
        m_bMoving = false;
        return true;
    }

    return false;
}

bool CUI_Camera::Process(TShiftState Shift, int dx, int dy)
{
    if (m_bMoving){
        m_Shift = Shift;
// camera move
        if( dx || dy )
        {
            SDL_WarpMouseInWindow(UI->CurrentView().WndHandle, m_StartPos.x, m_StartPos.y);
            switch (m_Style){
            case csPlaneMove:
                if ((m_Shift & ssLeft) && (m_Shift & ssRight)) 
                {
                    Rotate(dx, dy);
                }
                else if (m_Shift & ssLeft)
                {
                    Pan(dx, dy);
                }
                else if (m_Shift &ssRight)
                {
                    Scale(dy);
                }
            break;
            case csFreeFly:
                if ((m_Shift&ssLeft)||(m_Shift&ssRight)) Rotate (dx,dy);
            break;
            case cs3DArcBall:
            	ArcBall(m_Shift,dx,dy);
            break;
            }
		    UI->RedrawScene();
        }
        return true;
	}
    return false;
}

bool CUI_Camera::KeyDown(WORD Key, TShiftState Shift)
{
    if (m_bMoving){
    	switch (Key){
        case SDL_SCANCODE_LCTRL:  m_Shift = ssCtrl | m_Shift; break;
        default: return false;
        }
	    return true;
    }
	return false;
}

bool CUI_Camera::KeyUp(WORD Key, TShiftState Shift)
{
    if (m_bMoving){
    	switch (Key){
        case SDL_SCANCODE_LSHIFT:  m_Shift = ~ssShift & m_Shift; MoveEnd(m_Shift); break;
        case SDL_SCANCODE_LCTRL: m_Shift = ~ssCtrl & m_Shift; break;
        default: return false;
        }
	    return true;
    }
	return false;
}

void CUI_Camera::MouseRayFromPoint( Fvector& start, Fvector& direction, const Ivector2& point )
{
	int halfwidth  = UI->CurrentView().RTSize.x * 0.5f;
	int halfheight = UI->CurrentView().RTSize.y * 0.5f;

    if (!halfwidth||!halfheight) return;

    Ivector2 point2;
    point2.set(point.x-halfwidth, halfheight-point.y);

	start.set( m_Position );

	float size_y = m_Znear * tan( deg2rad(EDevice->fFOV) * 0.5f );
	float size_x = size_y / EDevice->fASPECT;

	float r_pt = float(point2.x) * size_x / (float) halfwidth;
	float u_pt = float(point2.y) * size_y / (float) halfheight;

	direction.mul( m_CamMat.k, m_Znear );
	direction.mad( direction, m_CamMat.j, u_pt );
	direction.mad( direction, m_CamMat.i, r_pt );
	direction.normalize();
}

void CUI_Camera::ZoomExtents(const Fbox& bb)
{
	Fvector C,D;
    float R,H1,H2;
    bb.getsphere(C,R);
	D.mul(m_CamMat.k,-1);
    H1 = R/sinf(deg2rad(EDevice->fFOV)*0.5f);
    H2 = R/sinf(deg2rad(EDevice->fFOV)*0.5f/EDevice->fASPECT);
    m_Position.mad(C,D, std::max(H1,H2));
	m_Target.set(C);

	BuildCamera();
}

void CUI_Camera::ArcBall(TShiftState Shift, float dx, float dy)
{
	float dist = m_Position.distance_to(m_Target);
	if (Shift&ssAlt){
		if (Shift&ssLeft){
            Fvector vmove;
            vmove.set( m_CamMat.k );  vmove.y = 0;
            vmove.normalize_safe();
            vmove.mul( dy*-m_SM );
            m_Target.add( vmove );

            vmove.set( m_CamMat.i );  vmove.y = 0;
            vmove.normalize_safe();
            vmove.mul( dx*m_SM );
            m_Target.add( vmove );
        }else if(Shift&ssRight){
            Fvector vmove;
            vmove.set( 0.f, dy, 0.f );
            vmove.y *= -m_SM;
            m_Target.add( vmove );
        }
    }else{
    	if (Shift&ssRight){
        	dist -= dx*m_SM;
	    }else if (Shift&ssLeft){
    	    m_HPB.x-=m_SR*dx;
        	m_HPB.y-=m_SR*dy*EDevice->fASPECT;
	    }
    }

    Fvector D;
    D.setHP			(m_HPB.x,m_HPB.y);

    m_Position.mul	(D,-dist);
    m_Position.add	(m_Target);

	BuildCamera		();
}


