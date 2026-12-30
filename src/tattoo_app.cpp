// The tattoo menu in a window of its own, without the game: the same editor (my_tattoo.cpp), drawn by Direct3D 11.
// It only reads the pictures and writes the plugin's own my_tattoo_worn.txt; the plugin puts the tattoos on at the next start of the game.
#define _CRT_SECURE_NO_WARNINGS
#include "my_tattoo.cpp"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <commdlg.h>
#include <tlhelp32.h>
#include <map>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(linker,"/SUBSYSTEM:WINDOWS")
using namespace mine;
namespace {
HWND wnd{};int wide=1320,high=1000;bool resized{};
const wchar_t* const title=L"Skindicate";
std::wstring gameDir,userDir;std::wstring loose() {return userDir+(onDisk(userDir+L"Any place")?L"Any place":L"Без места");} // the folder with the game or the loader, and the one with the pictures

// --- drawing: one quad at a time, a few hundred a frame ---
ID3D11Device* dev{};ID3D11DeviceContext* cx{};IDXGISwapChain* chain{};ID3D11RenderTargetView* target{};ID3D11Buffer* quad{};
struct Pic { ID3D11Texture2D* t; ID3D11ShaderResourceView* v; U w,h; };
std::map<U,Pic> pics;U nextPic=1;std::vector<D3D11_RECT> clips;
struct Quad { float p[4][4],c[2][4],size[4]; };                // corners x y u v; colours top and bottom; w h radius textured
const char shader[]=R"(cbuffer Q:register(b0){float4 p[4];float4 c[2];float4 s;float4 w;};Texture2D t:register(t0);SamplerState m:register(s0);
struct O{float4 p:SV_Position;float2 uv:U;float4 c:C;float2 l:L;};
O V(uint i:SV_VertexID){O o;o.p=float4(p[i].x/w.x*2-1,1-p[i].y/w.y*2,0,1);o.uv=p[i].zw;o.c=c[i>>1];o.l=float2(i&1,i>>1)*s.xy;return o;}
float4 P(O i):SV_Target{float4 c=i.c;if(s.w>0)c*=t.Sample(m,i.uv);if(s.z>0){float2 h=s.xy/2,q=abs(i.l-h)-h+s.z;c.a*=saturate(.5+s.z-length(max(q,0)));}return c;})";
bool deviceUp() {
    DXGI_SWAP_CHAIN_DESC d{};d.BufferCount=2;d.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.OutputWindow=wnd;d.SampleDesc.Count=1;d.Windowed=TRUE;d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    HRESULT h=E_FAIL;for(auto kind:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}) if(FAILED(h)) h=D3D11CreateDeviceAndSwapChain(nullptr,kind,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d,&chain,&dev,nullptr,&cx);
    if(FAILED(h)) return false;
    ID3DBlob *v{},*p{};ID3D11VertexShader* vs{};ID3D11PixelShader* ps{};
    if(FAILED(D3DCompile(shader,sizeof shader-1,nullptr,nullptr,nullptr,"V","vs_4_0",0,0,&v,nullptr)) || FAILED(D3DCompile(shader,sizeof shader-1,nullptr,nullptr,nullptr,"P","ps_4_0",0,0,&p,nullptr))) return false;
    dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs);dev->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps);
    D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(Quad)+16;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;dev->CreateBuffer(&b,nullptr,&quad);
    D3D11_BLEND_DESC e{};auto& r=e.RenderTarget[0];r.BlendEnable=TRUE;r.SrcBlend=D3D11_BLEND_SRC_ALPHA;r.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;r.BlendOp=r.BlendOpAlpha=D3D11_BLEND_OP_ADD;r.SrcBlendAlpha=D3D11_BLEND_ONE;r.DestBlendAlpha=D3D11_BLEND_ONE;r.RenderTargetWriteMask=15;ID3D11BlendState* bs{};dev->CreateBlendState(&e,&bs);
    D3D11_SAMPLER_DESC a{};a.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;a.AddressU=a.AddressV=a.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;a.MaxLOD=D3D11_FLOAT32_MAX;ID3D11SamplerState* ss{};dev->CreateSamplerState(&a,&ss);
    D3D11_RASTERIZER_DESC z{};z.FillMode=D3D11_FILL_SOLID;z.CullMode=D3D11_CULL_NONE;z.ScissorEnable=TRUE;z.DepthClipEnable=TRUE;ID3D11RasterizerState* rs{};dev->CreateRasterizerState(&z,&rs);
    if(!vs || !ps || !quad || !bs || !ss || !rs) return false;
    cx->VSSetShader(vs,nullptr,0);cx->PSSetShader(ps,nullptr,0);cx->VSSetConstantBuffers(0,1,&quad);cx->PSSetConstantBuffers(0,1,&quad);cx->PSSetSamplers(0,1,&ss);cx->OMSetBlendState(bs,nullptr,~0u);cx->RSSetState(rs);cx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    return true;
}
void targetUp() {
    if(target) {cx->OMSetRenderTargets(0,nullptr,nullptr);target->Release();target=nullptr;chain->ResizeBuffers(0,0,0,DXGI_FORMAT_UNKNOWN,0);}
    ID3D11Texture2D* b{};if(SUCCEEDED(chain->GetBuffer(0,IID_PPV_ARGS(&b)))) {dev->CreateRenderTargetView(b,nullptr,&target);b->Release();}
    RECT c;GetClientRect(wnd,&c);wide=std::max(1L,c.right);high=std::max(1L,c.bottom);
}
void clip() {const D3D11_RECT all{0,0,wide,high};cx->RSSetScissorRects(1,clips.empty()?&all:&clips.back());}
void put_(const float (&p)[4][4],const float* a,const float* b,float w,float h,float round,const Pic* t) {
    struct {Quad q;float s[4];} k{};memcpy(k.q.p,p,64);memcpy(k.q.c[0],a,16);memcpy(k.q.c[1],b,16);k.q.size[0]=w;k.q.size[1]=h;k.q.size[2]=std::min(round,std::min(w,h)/2);k.q.size[3]=t?1.f:0.f;k.s[0]=float(wide);k.s[1]=float(high);
    if(t) cx->PSSetShaderResources(0,1,&t->v);
    cx->UpdateSubresource(quad,0,nullptr,&k,0,0);cx->Draw(4,0);
}
void rect4(float x,float y,float w,float h,const float* a,const float* b,float round,const Pic* t) {const float p[4][4]={{x,y,0,0},{x+w,y,1,0},{x,y+h,0,1},{x+w,y+h,1,1}};put_(p,a,b,w,h,round,t);}
void VISE_CALL aRect(void*,float x,float y,float w,float h,float r,float g,float b,float a,float round) {const float c[4]={r,g,b,a};rect4(x,y,w,h,c,c,round,nullptr);}
void VISE_CALL aGrad(void*,float x,float y,float w,float h,float r,float g,float b,float a,float r1,float g1,float b1,float a1,int32_t) {const float c[4]={r,g,b,a},d[4]={r1,g1,b1,a1};rect4(x,y,w,h,c,d,0,nullptr);} // only downwards is used
void VISE_CALL aLine(void*,float x,float y,float X,float Y,float r,float g,float b,float a,float t) {
    const float n=std::max(.001f,std::hypot(X-x,Y-y)),u=(Y-y)/n*t/2,v=(x-X)/n*t/2,c[4]={r,g,b,a};const float p[4][4]={{x-u,y-v},{x+u,y+v},{X-u,Y-v},{X+u,Y+v}};put_(p,c,c,1,1,0,nullptr);
}
void VISE_CALL aPush(void*,float x,float y,float w,float h) {
    D3D11_RECT q{LONG(std::floor(x)),LONG(std::floor(y)),LONG(std::ceil(x+w)),LONG(std::ceil(y+h))};
    if(!clips.empty()) {const auto& o=clips.back();q={std::max(q.left,o.left),std::max(q.top,o.top),std::min(q.right,o.right),std::min(q.bottom,o.bottom)};}
    clips.push_back(q);clip();
}
void VISE_CALL aPop(void*) {if(!clips.empty()) clips.pop_back();clip();}
U VISE_CALL aMake(void*,U w,U h) {
    D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=d.ArraySize=1;d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    Pic p{nullptr,nullptr,w,h};if(FAILED(dev->CreateTexture2D(&d,nullptr,&p.t)) || FAILED(dev->CreateShaderResourceView(p.t,nullptr,&p.v))) return 0;
    pics[nextPic]=p;return nextPic++;
}
int32_t VISE_CALL aUpdate(void*,U id,const uint8_t* b,size_t n,U row) {const auto i=pics.find(id);if(i==pics.end() || n<size_t(row)*i->second.h) return 0;cx->UpdateSubresource(i->second.t,0,nullptr,b,row,0);return 1;}
int32_t VISE_CALL aDraw(void*,U id,float x,float y,float w,float h,float r,float g,float b,float a) {const auto i=pics.find(id);if(i==pics.end()) return 0;const float c[4]={r,g,b,a};rect4(x,y,w,h,c,c,0,&i->second);return 1;}
void VISE_CALL aFree(void*,U id) {const auto i=pics.find(id);if(i==pics.end()) return;i->second.v->Release();i->second.t->Release();pics.erase(i);}
void frame() {
    if(resized) {resized=false;targetUp();}
    if(!target) return;
    vise_draw_api_v1 d{};d.size=sizeof d;d.viewport_width=float(wide);d.viewport_height=float(high);d.draw_rect=aRect;d.draw_rect_gradient=aGrad;d.draw_line=aLine;d.push_clip_rect=aPush;d.pop_clip_rect=aPop;d.create_canvas=aMake;d.update_canvas=aUpdate;d.draw_canvas=aDraw;d.destroy_canvas=aFree;
    const D3D11_VIEWPORT v{0,0,float(wide),float(high),0,1};constexpr float back[4]={.055f,.05f,.075f,1};
    cx->OMSetRenderTargets(1,&target,nullptr);cx->RSSetViewports(1,&v);cx->ClearRenderTargetView(target,back);clips.clear();clip();
    aGrad(nullptr,0,0,float(wide),float(high),.17f,.155f,.215f,1,.055f,.05f,.075f,1,0);
    draw(nullptr,&d);
}

// --- what is worn ---
bool gameRuns() {
    if(!home.empty()) {const HANDLE f=CreateFileW((home+L"my_tattoo.asi").c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);if(f!=INVALID_HANDLE_VALUE) CloseHandle(f);else if(GetLastError()==ERROR_SHARING_VIOLATION) return true;} // loaded by a loader of any name
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(s==INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e{};e.dwSize=sizeof e;bool on_=false;
    for(BOOL k=Process32FirstW(s,&e);k && !on_;k=Process32NextW(s,&e)) for(auto n:{L"tequila.exe",L"vodka.exe",L"vodka-continued.exe",L"game_scarlett_master.exe"}) on_|=!_wcsicmp(e.szExeFile,n) || !_wcsnicmp(e.szExeFile,L"hustler",7) || !_wcsnicmp(e.szExeFile,L"tequila-native",14);
    CloseHandle(s);return on_;
}
void readBack() {loadWorn();for(int i:{1,0}) {as(i);want=saved;on.clear();for(size_t k=0;k<saved.size();k++) if(!places[k].empty()) on.push_back({saved[k],places[k]});}} // an unchanged one keeps the places it has in the save
void show(int who) {
    as(who);edited=who;body=&bodies[who && !bodies[1].t.empty()];
    std::lock_guard g(ed.lock);ed.list=want;ed.sel=-1;ed.drag=ed.pulled=ed.moved=ed.turn=ed.pan=false;ed.dirty=true;ed.wheelAt=0;ed.fitted.clear();ed.fits.clear();ed.tab=0;ed.goal={};
}
void work(Q now) { // what the plugin's tick does with the menu, without a body to dress
    bool save;if(changes(now,save) || save) {keep();std::lock_guard g(ed.lock);ed.hint=save?tr("Сохранено, в игре будет так же","Saved, the game will show the same"):"";}
    if(placed.exchange(false)) keep();
}
void bring(const std::wstring& src) { // one picture into the user's folder, under a name that is free there
    const size_t c=src.find_last_of(L"\\/")+1,e=src.find_last_of(L'.');if(e==std::wstring::npos || e<c) return;
    const std::wstring end=src.substr(e);bool kind=false;for(auto k:{L".png",L".webp",L".jpg",L".jpeg",L".bmp"}) kind|=!_wcsicmp(end.c_str(),k);
    if(!kind) return;
    for(int n=1;n<1000;n++) {
        const std::wstring to_=loose()+L"\\"+src.substr(c,e-c)+(n>1?L" ("+std::to_wstring(n)+L")":L"")+end;
        if(CopyFileW(src.c_str(),to_.c_str(),TRUE) || GetLastError()!=ERROR_FILE_EXISTS) return;
    }
}
void choose() {
    std::vector<wchar_t> b(1<<16);OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=wnd;o.lpstrFile=b.data();o.nMaxFile=DWORD(b.size());o.lpstrFilter=L"PNG, JPG, WEBP, BMP\0*.png;*.jpg;*.jpeg;*.webp;*.bmp\0";o.Flags=OFN_ALLOWMULTISELECT|OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&o)) return;
    const std::wstring dir=b.data();const wchar_t* p=b.data()+dir.size()+1;
    if(!*p) bring(dir);else for(;*p;p+=wcslen(p)+1) bring(dir+L"\\"+p);
}
void pressed(int b,Q now) {
    if(b==HER || b==HIM) {work(now);show(b==HIM);}
    else if(b==PICTURES) choose();
    else if(b==FOLDER) ShellExecuteW(wnd,L"open",loose().c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    else if(b==PLAY) {
        saveAsked=true;work(now);const size_t in=home.find(L"\\packages\\");const std::wstring dir=in==std::wstring::npos?gameDir:home.substr(0,in+1);
        const wchar_t* exe=L"";for(auto e:{L"tequila-launcher.exe",L"vodka-launcher.exe",L"tequila.exe",L"vodka.exe",L"vodka-continued.exe"}) if(!*exe && onDisk(dir+e)) exe=e; // another loader: its folder opens
        if(INT_PTR(ShellExecuteW(wnd,L"open",(dir+exe).c_str(),nullptr,dir.c_str(),SW_SHOWNORMAL))>32) DestroyWindow(wnd);
    }
}

LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l) {
    const float X=float(short(LOWORD(l))),Y=float(short(HIWORD(l)));
    switch(m) {
    case WM_MOUSEMOVE: {
        float x,y;{std::lock_guard g(ed.lock);x=ed.x;y=ed.y;}mouseMove(X-x,Y-y);
        return 0;}
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: SetCapture(h);proc(h,WM_MOUSEMOVE,w,l);if(m==WM_LBUTTONDOWN) mouseLeft(true);else mouseRight(true);return 0;
    case WM_LBUTTONUP: mouseLeft(false);if(!(w&MK_RBUTTON)) ReleaseCapture();return 0;
    case WM_RBUTTONUP: mouseRight(false);if(!(w&MK_LBUTTON)) ReleaseCapture();return 0;
    case WM_CAPTURECHANGED: if(!GetAsyncKeyState(VK_LBUTTON) && !GetAsyncKeyState(VK_RBUTTON)) {mouseLeft(false);std::lock_guard g(ed.lock);ed.pan=false;}return 0;
    case WM_MOUSEWHEEL: mouseWheel(short(HIWORD(w)),GetTickCount64());return 0;
    case WM_KEYDOWN: case WM_KEYUP: if(w!='T') key(U(w),m==WM_KEYDOWN,GetTickCount64());return 0;
    case WM_KILLFOCUS: {std::lock_guard g(ed.lock);for(bool& b:ed.down) b=false;ed.shift=ed.ctrl=false;return 0;}
    case WM_SETCURSOR: if(LOWORD(l)==HTCLIENT) {SetCursor(nullptr);return TRUE;}break;             // the menu draws its own
    case WM_DROPFILES: {const HDROP d=HDROP(w);for(U i=0,n=DragQueryFileW(d,~0u,nullptr,0);i<n;i++) {std::wstring p(DragQueryFileW(d,i,nullptr,0),0);DragQueryFileW(d,i,p.data(),U(p.size())+1);bring(p);}DragFinish(d);return 0;}
    case WM_GETMINMAXINFO: reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={640,540};return 0;
    case WM_SIZE: resized=w!=SIZE_MINIMIZED;return 0;
    case WM_DESTROY: PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
FILE* logFile{};
void VISE_CALL logged(void*,vise_log_level_t,vise_str_view_t t) {if(logFile) {fprintf(logFile,"%.*s\n",int(t.len),t.data);fflush(logFile);}}
int fail(const char* ru,const char* en) {const std::string t=tr(ru,en);std::wstring w(t.size()+1,0);MultiByteToWideChar(CP_UTF8,0,t.c_str(),-1,w.data(),int(w.size()));MessageBoxW(nullptr,w.c_str(),title,MB_ICONINFORMATION);return 1;}
bool findPlaces(std::wstring dir) { // from the program's own folder upwards, or the one given
    for(int up=0;up<4 && home.empty();up++) {
        if(onDisk(dir+L"plugins\\my_tattoo.asi") && hasTool(dir+L"Skindicate\\")) {home=dir+L"plugins\\";gameDir=dir;userDir=dir+L"Skindicate\\";break;} // next to the loader, as the installer puts it
        WIN32_FIND_DATAW f;const HANDLE h=FindFirstFileW((dir+L"Tequila*").c_str(),&f);std::wstring best;
        if(h!=INVALID_HANDLE_VALUE) {do {const std::wstring p=dir+f.cFileName+L"\\packages\\tequila-native\\plugins\\";if(p>best && GetFileAttributesW((p+L"my_tattoo.asi").c_str())!=INVALID_FILE_ATTRIBUTES) best=p;} while(FindNextFileW(h,&f));FindClose(h);}
        if(!best.empty()) {home=best;gameDir=dir;userDir=dir+L"Мои тату\\";}
        dir=dir.substr(0,dir.find_last_of(L'\\',dir.size()-2)+1);if(dir.size()<3) break;
    }
    return !home.empty();
}
void savePicture(const std::wstring& to_) { // of the window, for the check by eye
    ID3D11Texture2D *b{},*c{};chain->GetBuffer(0,IID_PPV_ARGS(&b));D3D11_TEXTURE2D_DESC d;b->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;dev->CreateTexture2D(&d,nullptr,&c);cx->CopyResource(c,b);
    D3D11_MAPPED_SUBRESOURCE m;if(FAILED(cx->Map(c,0,D3D11_MAP_READ,0,&m))) return;
    std::vector<uint8_t> o(size_t(d.Width)*d.Height*4);for(U y=0;y<d.Height;y++) for(U x=0;x<d.Width;x++) {const uint8_t* q=static_cast<uint8_t*>(m.pData)+y*m.RowPitch+x*4;uint8_t* t=&o[(size_t(y)*d.Width+x)*4];t[0]=q[2];t[1]=q[1];t[2]=q[0];t[3]=255;}
    BITMAPFILEHEADER f{0x4D42,DWORD(54+o.size()),0,0,54};BITMAPINFOHEADER i{40,LONG(d.Width),-LONG(d.Height),1,32,0,0,0,0,0,0};FILE* w{};if(!_wfopen_s(&w,to_.c_str(),L"wb") && w) {fwrite(&f,14,1,w);fwrite(&i,40,1,w);fwrite(o.data(),1,o.size(),w);fclose(w);}
    cx->Unmap(c,0);c->Release();b->Release();
}
}
// Arguments, for the check only: "test" <folder with the game> <file for the pictures of the window>
int WINAPI wWinMain(HINSTANCE self,HINSTANCE,PWSTR,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int n=0;wchar_t** args=CommandLineToArgvW(GetCommandLineW(),&n);const bool test=n>3 && !wcscmp(args[1],L"test");if(test) logFile=_wfopen((std::wstring(args[3])+L".log").c_str(),L"w");
    static vise_host_api_v1 none{};none.log=logged;api=&none;offline=true;
    wchar_t p[MAX_PATH]{};GetModuleFileNameW(nullptr,p,MAX_PATH);std::wstring dir=test?args[2]:p;if(!test) dir.resize(dir.find_last_of(L'\\')+1);
    if(!findPlaces(dir)) return fail("Не нашёл мод рядом. Программа должна лежать в папке Skindicate рядом с папкой plugins.","The mod was not found. This program belongs into the folder Skindicate, next to the folder plugins.");
    CreateMutexW(nullptr,FALSE,L"my_tattoo_app");if(!test && GetLastError()==ERROR_ALREADY_EXISTS) {if(HWND o=FindWindowW(L"my_tattoo_app",nullptr)) {ShowWindow(o,SW_RESTORE);SetForegroundWindow(o);}return 0;}
    if(!test && gameRuns()) return fail("Игра запущена: тату в ней меняются клавишей T. Эта программа для времени без игры.","The game is running: press T in it. This program is for the time without the game.");
    load();if(views.empty() || bodies[0].t.empty()) return fail("Нет картинок тату. Запусти «Добавить в игру» рядом с этой программой.","There are no pictures. Run \"Add to game\" next to this program.");
    readBack();drop_=userDir;
    WNDCLASSW c{};c.style=CS_HREDRAW|CS_VREDRAW;c.lpfnWndProc=proc;c.hInstance=self;c.lpszClassName=L"my_tattoo_app";c.hIcon=LoadIconW(self,MAKEINTRESOURCEW(1));RegisterClassW(&c);
    RECT a{};SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0);const float k=std::min({1.f*float(a.bottom-a.top)*.9f/1000,float(a.right-a.left)*.95f/1320});RECT r{0,0,test?1320:LONG(1320*k),test?1000:LONG(1000*k)};constexpr DWORD style=WS_OVERLAPPEDWINDOW;AdjustWindowRect(&r,style,FALSE);
    const int W=r.right-r.left,H=r.bottom-r.top;wnd=CreateWindowW(c.lpszClassName,title,style,(a.left+a.right-W)/2,(a.top+a.bottom-H)/2,W,H,nullptr,nullptr,self,nullptr);
    {BOOL dark=TRUE;DwmSetWindowAttribute(wnd,20,&dark,sizeof dark);}
    if(!deviceUp()) return fail("Не получилось начать рисовать: обнови драйвер видеокарты.","Drawing could not be started: update the graphics driver.");
    targetUp();DragAcceptFiles(wnd,TRUE);if(!test) ShowWindow(wnd,SW_SHOW);
    ed.W=float(wide);ed.H=float(high);ed.layers=true;show(0);ed.spin=true;open_=true;painter=std::thread(paint);feeder=std::thread(feed);
    Q looked=0,began=GetTickCount64();int step=0,code=0;
    const auto at_=[&](int b){float x,y;{std::lock_guard g(ed.lock);const Rect q=layout().button[b];x=q.x+q.w/2;y=q.y+q.h/2;}const LPARAM l=MAKELPARAM(int(x),int(y));SendMessageW(wnd,WM_LBUTTONDOWN,MK_LBUTTON,l);SendMessageW(wnd,WM_LBUTTONUP,0,l);};
    for(MSG m{};m.message!=WM_QUIT;) {
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) {if(m.message==WM_QUIT) break;TranslateMessage(&m);DispatchMessageW(&m);}
        if(m.message==WM_QUIT) break;
        const Q now=GetTickCount64();const int b=appAsked.exchange(NONE);if(b!=NONE) pressed(b,now);
        if(!IsWindow(wnd)) continue;
        work(now);
        if(!test && now-looked>1000) {looked=now;if(gameRuns()) {work(now);DestroyWindow(wnd);continue;}} // everything is in the file already; from now on it is the game's
        frame();if(!test && IsIconic(wnd)) Sleep(50);
        if(test) { // both people, one tattoo put on and saved, a new picture
            const std::wstring out=args[3];auto pic=[&](const wchar_t* t){savePicture(out+t);};static size_t had;static int was;
            if(step==0 && now-began>1500) {pic(L"_her.bmp");had=ed.list.size();{std::lock_guard g(ed.lock);ed.spin=false;ed.goal.ang=0;if(ed.list.size()<mostWorn) add(pictures[0]);}applyAsked=true;step++;}
            else if(step==1 && now-began>3000) {if(want.size()!=had+1) code|=2;pic(L"_added.bmp");at_(HIM);step++;}
            else if(step==2 && now-began>4500) {if(me!=1) code|=4;pic(L"_his.bmp");at_(LANG);step++;was=int(pictures.size());bring(out+L"_new.png");}
            else if(step==3 && (int(pictures.size())>was || now-began>60000)) {if(int(pictures.size())!=was+1 || !pictures.back().fresh) code|=8;step++;began=now-60000;}
            else if(step==4 && now-began>61500) {pic(L"_en.bmp");at_(LANG);at_(HER);step++;}
            else if(step==5 && now-began>62000) {at_(UNDO);step++;}
            else if(step==6 && now-began>62500) {if(me || want.size()!=had) code|=16;at_(SAVE);step++;}
            else if(step==7 && now-began>63000) DestroyWindow(wnd);
        }
        chain->Present(test?0:1,0);if(test) Sleep(5);
    }
    feedEnd=true;feeder.join();closeEditor();return code;
}
