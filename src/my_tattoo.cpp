#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <chrono>
#include <windows.h>
#include "sdk_vise.h"
#include "image_1021.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <array>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#pragma comment(lib,"user32.lib")

// Game build 1.0.2.1 / VISE.
// Own pictures (mods/textures/my-tattoos) anywhere on Lucia's and Jason's bodies, several at once, put on with a mouse editor.
// Each one borrows tattoos of the game in memory only: their picture and their place on the skin sheets. Both are given back
// when the own tattoo comes off, so the game's tattoos stay as they were.
namespace mine {
using U=uint32_t;
using Q=uint64_t;
#include "my_tattoo_slots.h"
#include "sign.h"
constexpr int slotCount=int(std::size(stock));
constexpr U people[2]={0xD058819F,0x072B3FF4}, models[2]={0x3F959856,0x1545B75D}, look=0x3DB5F65A, fresh=0x44E21C90, first=0x7E3A4969; // first: the one 0.1 and 0.2 borrowed
constexpr Q peopleRva=0x078ABA10, setsRva=0x078A34D8, showRva=0x027C6390, catalogRva=0x0ABB8E50,
            enterRva=0x00004B40, leaveRva=0x04D9DAB0, nativeLockRva=0x0AAD44E0;
constexpr Q nInsert=0x702229C7017811F7, nRemove=0x015459341C6A1F83, nBlock=0xF863094301664992; // PAD::DISABLE_CONTROL_ACTION
constexpr size_t mostWorn=40;                                 // on one person
constexpr int rowsMost=16;                                    // of the list of layers seen at once, the wheel shows the rest
const char* const names_[2]={"Lucia","Jason"};
int me=0;                                                      // whose the state below is, see as()

const vise_host_api_v1* api{};
Q base{};
vise_handle_t tickId{}, hudId{};
void note(const char* t,vise_log_level_t l=VISE_LOG_INFO) {
    char b[400];int n=sprintf_s(b,"my_tattoo: %.380s",t);
    api->log(api->ctx,l,{b,size_t(n)});
}
template<class T> T at(Q p,size_t o=0) {T v;memcpy(&v,reinterpret_cast<const char*>(p)+o,sizeof v);return v;}
template<class F> F fn(Q rva) {return reinterpret_cast<F>(base+rva);}
bool close(float a,float b) {return std::fabs(a-b)<1e-4f;}
std::atomic<bool> beside{true};                               // the person played stands beside the menu, shown by the game itself
std::atomic<bool> english{true};                                  // the words of the menu; the file remembers it
const char* tr(const char* ru,const char* en) {return english?en:ru;}

// --- the pictures and the body views, made by the drop folder's script ---
struct Cell { uint8_t piece,sheet,tile,zero; float u,v; };
static_assert(sizeof(Cell)==12);
struct View { std::string name; int gw,gh,fw,fh; std::vector<Cell> cells; float tall() const {return float(gh)/float(gw);} };
struct Picture { Q key; int view; float x,y,w,h; std::string name; std::vector<uint8_t> small,tiny; bool fresh=false; std::string whole; Q grey=0; }; // fresh: came while the game runs; whole: the same for all pieces cut from one drawing over the whole body, they are one tattoo; grey: its copy in black and white, a coloured one has it
constexpr int side=384,small=128;                             // of a picture's preview, large and for the row
std::vector<View> views;
constexpr size_t mostPictures=1000;                           // reserved at once: one more may come while others read them
std::vector<Picture> pictures;
struct Item { std::string name; std::vector<int> pics; bool set; }; // what the row shows: one picture, both arms of one, or all of one name for the whole body
std::vector<Item> shelf;
const char* viewName(const std::string& n) {
    static const char* const en[][2]={{"Спина","Back"},{"Перед","Front"},{"Ноги сзади","Legs, back"},{"Ноги спереди","Legs, front"},{"Руки","Arms"},{"Лицо","Face"}};
    if(english) for(auto& e:en) if(n==e[0]) return e[1];
    return n.c_str();
}
void arrange() {
    shelf.clear();std::vector<Item> one;
    for(int i=0;i<int(pictures.size());i++) {
        const Picture& p=pictures[size_t(i)];
        if(!p.whole.empty()) {
            const auto o=std::find_if(shelf.begin(),shelf.end(),[&](auto& t){return pictures[size_t(t.pics[0])].whole==p.whole;});
            if(o==shelf.end()) shelf.push_back({p.name,{i},true});else o->pics.push_back(i);
            continue;
        }
        auto in=[&](std::vector<Item>& l,bool view){for(auto& t:l) {const Picture& q=pictures[size_t(t.pics[0])];if(q.whole.empty() && p.view>=0 && q.view>=0 && q.name==p.name && (!view || q.view==p.view)) {t.pics.push_back(i);return;}}l.push_back({p.name,{i},false});};
        in(shelf,false);in(one,true);
    }
    std::erase_if(shelf,[](auto& t){if(t.set) return false;for(int i:t.pics) if(pictures[size_t(i)].view!=pictures[size_t(t.pics[0])].view) return false;return true;});
    for(auto& t:shelf) t.set=true;
    for(auto& t:one) {if(pictures[size_t(t.pics[0])].view>=0 && std::any_of(shelf.begin(),shelf.end(),[&](auto& s){return s.set && s.name==t.name && pictures[size_t(s.pics[0])].whole.empty();})) t.name=t.name+": "+viewName(views[size_t(pictures[size_t(t.pics[0])].view)].name);}
    shelf.insert(shelf.end(),one.begin(),one.end());
    std::stable_partition(shelf.begin(),shelf.end(),[](const Item& t){return pictures[size_t(t.pics[0])].fresh;});
}
std::wstring folder;                                          // set by the test, else found from the plugin's own place
bool offline{};                                               // tattoo_app.cpp: this menu in a window of its own, without the game
std::wstring home;                                            // its: where the plugin is
std::wstring own(const wchar_t* end) {                        // a file next to the plugin
    if(!home.empty()) return home+end;
    HMODULE self{};wchar_t p[MAX_PATH]{};
    GetModuleHandleExW(6,reinterpret_cast<const wchar_t*>(&note),&self);
    GetModuleFileNameW(self,p,MAX_PATH);
    std::wstring s=p;return s.substr(0,s.find_last_of(L'\\')+1)+end;
}
// Something else, say a virus scanner, may hold a file for a moment.
FILE* openFile(const std::wstring& p,const wchar_t* mode) {
    for(int k=0;;k++) {FILE* f{};const errno_t e=_wfopen_s(&f,p.c_str(),mode);if(!e && f) return f;if(e==ENOENT || k==10) return nullptr;Sleep(15);}
}
bool readFile(const std::wstring& p,std::vector<uint8_t>& b,size_t most) {
    b.clear();FILE* const f=openFile(p,L"rb");
    if(!f) return false;
    fseek(f,0,SEEK_END);const long n=ftell(f);rewind(f);
    bool ok=n>=0 && size_t(n)<=most;
    if(ok) {b.resize(size_t(n));ok=fread(b.data(),1,b.size(),f)==b.size();}
    fclose(f);return ok;
}
bool within(float v,float a,float b) {return v>=a && v<=b;}   // false for NaN
bool readViews(const std::vector<uint8_t>& b,std::vector<View>& out) {
    out.clear();
    if(b.size()<8 || memcmp(b.data(),"MTV1",4)) return false;
    const U n=at<U>(Q(b.data()),4);size_t o=8;
    if(!n || n>12) return false;
    for(U i=0;i<n;i++) {
        if(b.size()-o<48) return false;
        char name[33]{};memcpy(name,&b[o],32);
        U d[4];memcpy(d,&b[o+32],16);o+=48;
        for(U v:d) if(v<8 || v>2048) return false;
        const size_t c=size_t(d[0])*d[1],p=size_t(d[2])*d[3]*4;
        if(b.size()-o<c*sizeof(Cell)+p) return false;
        View v{name,int(d[0]),int(d[1]),int(d[2]),int(d[3]),std::vector<Cell>(c)};
        memcpy(v.cells.data(),&b[o],c*sizeof(Cell));o+=c*sizeof(Cell);
        for(Cell& q:v.cells) if(q.piece>3 || q.sheet<2 || q.sheet>4 || !within(q.u,-3,3) || !within(q.v,-3,3)) q=Cell{}; // no skin there
        o+=p;                                                 // a flat drawing of the view, no longer needed
        out.push_back(std::move(v));
    }
    return true;
}
// --- the turning figure: Lucia or Jason, smooth like a shop window's figure, arms spread; every dot of it knows its place on the skin sheets ---
struct Vert { float p[3],n[3],at[2],cloth,uv[3][2],kind; };   // at: on the picture; kind: 1 head, 2 torso, 3 legs (cloth: of what it covers), 4 eyes, 5 hair
static_assert(sizeof(Vert)==64);
constexpr int levels=6;                                       // the picture and its smaller copies, each half of the one before
struct Body { std::vector<Vert> v; std::vector<U> t; std::vector<float> wide,dense; int w=0,h=0; std::vector<uint8_t> pic[levels]; } bodies[2],*body=bodies; // wide: metres across each view; dense: dots of the picture per metre, log2, by triangle
bool readBody(const std::vector<uint8_t>& b,Body& o) {
    o={};U n[5];
    if(b.size()<24 || memcmp(b.data(),"MTB2",4)) return false;
    memcpy(n,&b[4],20);
    if(n[0]>200000 || n[1]>200000 || n[2]>12 || n[3]<64 || n[4]<64 || n[3]>4096 || n[4]>4096 || n[3]%64 || n[4]%64 ||
       b.size()!=24+size_t(n[2])*4+size_t(n[0])*sizeof(Vert)+size_t(n[1])*12+size_t(n[3])*n[4]*3) return false;
    o.wide.resize(n[2]);o.v.resize(n[0]);o.t.resize(size_t(n[1])*3);
    o.w=int(n[3]);o.h=int(n[4]);o.pic[0].resize(size_t(n[3])*n[4]*3);
    size_t at_=24;auto get=[&](auto& v){if(!v.empty()) memcpy(v.data(),&b[at_],v.size()*sizeof v[0]);at_+=v.size()*sizeof v[0];};
    get(o.wide);get(o.v);get(o.t);get(o.pic[0]);
    for(U i:o.t) if(i>=n[0]) return false;
    for(auto& v:o.v) for(const float* f=v.p;f<=&v.kind;f++) if(!within(*f,-100,100)) return false;
    for(int l=1;l<levels;l++) {
        const int W=o.w>>l,H=o.h>>l;const auto& a=o.pic[l-1];o.pic[l].resize(size_t(W)*size_t(H)*3);
        for(int y=0;y<H;y++) for(int x=0;x<W;x++) for(int k=0;k<3;k++) {const size_t i=(size_t(y)*2*size_t(W)*2+size_t(x)*2)*3+size_t(k),d=size_t(W)*6;o.pic[l][(size_t(y)*size_t(W)+size_t(x))*3+size_t(k)]=uint8_t((a[i]+a[i+3]+a[i+d]+a[i+d+3]+2)/4);}
    }
    for(size_t t=0;t<o.t.size();t+=3) {
        const Vert &a=o.v[o.t[t]],&c=o.v[o.t[t+1]],&d=o.v[o.t[t+2]];float e[3],f[3];for(int i=0;i<3;i++) {e[i]=c.p[i]-a.p[i];f[i]=d.p[i]-a.p[i];}
        const float area=std::hypot(e[1]*f[2]-e[2]*f[1],e[2]*f[0]-e[0]*f[2],e[0]*f[1]-e[1]*f[0]),dots=std::fabs((c.at[0]-a.at[0])*(d.at[1]-a.at[1])-(d.at[0]-a.at[0])*(c.at[1]-a.at[1]))*float(o.w)*float(o.h);
        o.dense.push_back(.5f*std::log2(std::max(dots,1e-6f)/std::max(area,1e-12f)));
    }
    return n[0] && n[1];
}
// Where head, torso and legs meet and a sheet runs on from one to the other: its place there.
struct Joint { U sheet,pieces; float u,v; };
std::vector<Joint> meets;
void findJoints(const Body& b) {
    meets.clear();std::map<std::array<int,3>,std::vector<const Vert*>> at_;
    for(const Vert& v:b.v) if(v.kind<4) at_[{int(std::lround(v.p[0]*1e4f)),int(std::lround(v.p[1]*1e4f)),int(std::lround(v.p[2]*1e4f))}].push_back(&v);
    for(auto& [k,l]:at_) for(auto* a:l) for(auto* c:l) if(a->kind<c->kind) for(int s=0;s<2;s++)
        if(a->uv[s][0]>-3 && std::fabs(a->uv[s][0]-c->uv[s][0])+std::fabs(a->uv[s][1]-c->uv[s][1])<.01f) meets.push_back({U(s)+2,1u<<(int(a->kind)-1)|1u<<(int(c->kind)-1),a->uv[s][0],a->uv[s][1]});
}
std::wstring shelfDir;                                        // where the pictures of the mod are
bool readRow(char* s,Picture& p) { // a line of list.txt with its preview
    int used=0;p={};
    if(sscanf_s(s,"%llx\t%d\t%f\t%f\t%f\t%f\t%n",&p.key,&p.view,&p.x,&p.y,&p.w,&p.h,&used)<6 || !used || (p.key&3)!=2 || p.view<-1 || p.view>=int(views.size())) return false;
    if(p.view<0) {if(!within(p.w,.02f,2) || !within(p.h,.02f,2)) p.w=p.h=.35f;}
    else if(!within(p.x,-1,2) || !within(p.y,-1,3) || !within(p.w,.005f,4) || !within(p.h,.005f,4)) return false;
    p.name=s+used;if(const size_t tab=p.name.find('\t');tab!=std::string::npos) {p.whole=p.name.substr(tab+1);p.name.resize(tab);}
    wchar_t n[40];swprintf_s(n,L"%016llX.rgba",p.key);
    if(!readFile(shelfDir+n,p.small,side*side*4) || p.small.size()!=side*side*4) return false;
    p.tiny.resize(small*small*4);
    for(int y=0;y<small;y++) for(int x=0;x<small;x++) {   // the mean of 3x3, colours by how solid they are
        int c[4]{};for(int j=0;j<9;j++) {const uint8_t* q=&p.small[size_t((y*3+j/3)*side+x*3+j%3)*4];for(int k=0;k<3;k++) c[k]+=q[k]*q[3];c[3]+=q[3];}
        uint8_t* o=&p.tiny[size_t(y*small+x)*4];for(int k=0;k<3;k++) o[k]=uint8_t(c[3]?c[k]/c[3]:0);o[3]=uint8_t(c[3]/9);
    }
    return true;
}
template<class F> bool eachRow(F f,const wchar_t* name=L"list.txt") { // the lines of list.txt
    FILE* const file=openFile(shelfDir+name,L"rb");if(!file) return false;
    char line[600];
    while(fgets(line,sizeof line,file)) {char* s=line;if(!strncmp(s,"\xEF\xBB\xBF",3)) s+=3;s[strcspn(s,"\r\n")]=0;if(*s) f(s);}
    fclose(file);return true;
}
// The legs of the views on two more sheets. The fourth is the legs' own: each leg there is a pipe cut open at the back, from the crotch down.
// The front's goes all the way round a leg too, cut along the inside; the back's ends at the shin.
struct Legs { std::vector<Cell> front,own; };
std::vector<Legs> legsRound;
constexpr float ownTop=.165f,ownEnd=.87f;                     // the crotch and the ankle on the legs' own sheet
void findLegs(const Body& b) {
    legsRound.assign(views.size(),{});
    for(size_t i=0;i<views.size();i++) {
        const auto& cells=views[i].cells;Legs& out=legsRound[i];out.front.resize(cells.size());out.own.resize(cells.size());
        std::map<std::array<int,3>,std::vector<int>> near_;constexpr float n=64;
        for(int c=0;c<int(cells.size());c++) if(const Cell& k=cells[size_t(c)];k.piece==3 && k.sheet<4) near_[{k.sheet-2,int(std::floor(k.u*n)),int(std::floor(k.v*n))}].push_back(c);
        if(near_.empty()) continue;
        for(size_t t=0;t<b.t.size();t+=3) {
            const Vert* q[3]={&b.v[b.t[t]],&b.v[b.t[t+1]],&b.v[b.t[t+2]]};if(q[0]->kind!=3) continue;
            float lo[6],hi[6];bool ok[3];
            for(int j=0;j<6;j++) {const float x[3]={(&q[0]->uv[0][0])[j],(&q[1]->uv[0][0])[j],(&q[2]->uv[0][0])[j]};lo[j]=std::min({x[0],x[1],x[2]});hi[j]=std::max({x[0],x[1],x[2]});}
            for(int j=0;j<3;j++) ok[j]=lo[j*2]>-1 && hi[j*2]<2 && hi[j*2]-lo[j*2]<.25f && hi[j*2+1]-lo[j*2+1]<.25f; // not one across a cut
            for(int s=0;s<2;s++) {
                const float *A=q[0]->uv[s],*B=q[1]->uv[s],*C=q[2]->uv[s],d=(B[0]-A[0])*(C[1]-A[1])-(C[0]-A[0])*(B[1]-A[1]);if(!ok[s] || std::fabs(d)<1e-12f) continue;
                for(int x=int(std::floor(lo[s*2]*n));x<=int(std::floor(hi[s*2]*n));x++) for(int y=int(std::floor(lo[s*2+1]*n));y<=int(std::floor(hi[s*2+1]*n));y++) {
                    const auto l=near_.find({s,x,y});if(l==near_.end()) continue;
                    for(int c:l->second) {
                        const float u=cells[size_t(c)].u-A[0],v=cells[size_t(c)].v-A[1],k=(u*(C[1]-A[1])-v*(C[0]-A[0]))/d,m=(v*(B[0]-A[0])-u*(B[1]-A[1]))/d;
                        if(k<-.001f || m<-.001f || k+m>1.001f) continue;
                        auto at_=[&](int j,int w){return q[0]->uv[j][w]*(1-k-m)+q[1]->uv[j][w]*k+q[2]->uv[j][w]*m;};
                        if(ok[0]) out.front[size_t(c)]=Cell{3,2,0,0,at_(0,0),at_(0,1)};
                        if(ok[2] && lo[5]>=ownTop) out.own[size_t(c)]=Cell{3,4,0,0,at_(2,0),at_(2,1)};
                    }
                }
            }
        }
    }
}
int load() { // how many pictures; anything broken is left out
    std::wstring& d=shelfDir;d=folder;
    std::vector<uint8_t> b;
    if(d.empty()) for(auto up:{L"..\\..\\..\\mods\\textures\\my-tattoos\\",L"..\\mods\\textures\\my-tattoos\\",L"VODKA Shared\\mods\\textures\\my-tattoos\\"}) if(d.empty() && readFile(own(up)+L"views.bin",b,1<<28)) d=own(up);
    pictures.clear();pictures.reserve(mostPictures);shelf.clear();
    if(d.empty() || !readFile(d+L"views.bin",b,1<<28) || !readViews(b,views)) {views.clear();note("no body views (views.bin), nothing to show",VISE_LOG_WARN);return 0;}
    if(!readFile(d+L"body.bin",b,1<<26) || !readBody(b,bodies[0]) || bodies[0].wide.size()!=views.size()) {bodies[0]={};note("no figure (body.bin of this version), so no editor",VISE_LOG_WARN);}
    findJoints(bodies[0]);findLegs(bodies[0]);
    if(!readFile(d+L"body_jason.bin",b,1<<26) || !readBody(b,bodies[1]) || bodies[1].wide.size()!=views.size()) {bodies[1]={};note("no figure of Jason (body_jason.bin), hers is shown for him",VISE_LOG_WARN);}
    int bad=0;
    if(!eachRow([&](char* s){Picture p;if(pictures.size()>=mostPictures) return;if(readRow(s,p)) pictures.push_back(std::move(p));else bad++;})) {note("no list of pictures (list.txt)",VISE_LOG_WARN);return 0;}
    eachRow([](char* s){Q k,g;if(sscanf_s(s,"%llx\t%llx",&k,&g)==2 && (g&3)==2) for(Picture& p:pictures) if(p.key==k) p.grey=g;},L"grey.txt");
    arrange();
    char t[120];sprintf_s(t,"%zu pictures, %d left out, %zu body views",pictures.size(),bad,views.size());note(t);
    return int(pictures.size());
}
const Picture* find(Q key) {for(auto& p:pictures) if(p.key==key) return &p;return nullptr;}
bool together_(Q a,Q b) {const Picture *p=find(a),*q=find(b);return p && q && !p->whole.empty() && p->whole==q->whole;} // pieces of one tattoo

// --- a tattoo's place on a view -> its matrices on the skin sheets ---
struct Worn { Q key; int view; float x,y,w,h,turn; bool off=false,grey=false; int fade=0; bool operator==(const Worn&) const=default; }; // fade: of 100, how much of the skin shows through
constexpr int fadeMost=90;
Q picOf(const Worn& t) {const Picture* p=t.grey?find(t.key):nullptr;return p && p->grey?p->grey:t.key;} // what the game is to show of it
struct Fit { U sheet,pieces; float m[6],lo=-99,hi=99,up=-9,down=9; bool cap=false,more=false; }; // more: past the cut of a leg, see oneLegParts(); lo, hi, up, down: the part of the sheet it is drawn on; cap: on the shoulder, see shoulder()
                                     // tu=u*m0+v*m2+m4, tv=u*m1+v*m3+m5
// The picture's own coordinates (0..1 inside) of a point of the view.
void inside(const Worn& t,float x,float y,float& a,float& b) {
    const float c=std::cos(t.turn),s=std::sin(t.turn),dx=x-t.x,dy=y-t.y;
    a=(dx*c+dy*s)/t.w+.5f;b=(dy*c-dx*s)/t.h+.5f;
}
struct Sums { double n{},u{},v{},uu{},uv{},vv{},a{},b{},ua{},va{},ub{},vb{},aa{},bb{}; };
bool solve(const Sums& s,float* m,double& miss) { // least squares, and how far off it is
    if(s.n<6) return false;
    const double u=s.u/s.n,v=s.v/s.n,a=s.a/s.n,b=s.b/s.n,uu=s.uu/s.n-u*u,uv=s.uv/s.n-u*v,vv=s.vv/s.n-v*v,
                 ua=s.ua/s.n-u*a,va=s.va/s.n-v*a,ub=s.ub/s.n-u*b,vb=s.vb/s.n-v*b,d=uu*vv-uv*uv;
    if(d<1e-12 || d<1e-4*uu*vv) return false;
    const double m0=(ua*vv-va*uv)/d,m2=(va*uu-ua*uv)/d,m1=(ub*vv-vb*uv)/d,m3=(vb*uu-ub*uv)/d;
    miss=std::sqrt(std::max(0.,s.aa/s.n-a*a-m0*ua-m2*va)+std::max(0.,s.bb/s.n-b*b-m1*ub-m3*vb));
    const double r[6]={m0,m1,m2,m3,a-u*m0-v*m2,b-u*m1-v*m3};
    for(int i=0;i<6;i++) m[i]=float(r[i]);
    return std::fabs(m0*m3-m1*m2)>1e-4;
}
bool lines=true;                                              // the game keeps the lines of a place where write() puts them
// The arms lie side by side on their sheet, each cut open along one side: what reaches past that cut would come out on the other arm. It goes on at this arm's other edge instead.
void round_(std::vector<Fit>& l,U arm) {
    if(!lines) return;
    for(size_t i=0,n=l.size();i<n;i++) {
        Fit f=l[i];if(f.sheet!=4 || f.pieces!=2) continue;
        const float d=f.m[0]*f.m[3]-f.m[1]*f.m[2],T=float(arm);float a=99,b=-99;
        for(int c=0;c<4;c++) {const float u=((float(c&1)-f.m[4])*f.m[3]-(float(c>>1)-f.m[5])*f.m[2])/d;a=std::min(a,u);b=std::max(b,u);}
        l[i].lo=f.lo=T;l[i].hi=f.hi=T+1;
        for(float k:{a<T-.03f?-1.f:0.f,b>T+1.03f?1.f:0.f}) if(k!=0) {Fit g=f;g.m[4]+=k*f.m[0];g.m[5]+=k*f.m[1];l.push_back(g);}
    }
}
// The arm's skin runs on over the shoulder, but the skin's plain layout has that with the trunk, out of the arms' frame: a tattoo ended in a straight cut there.
// It gets a part of its own on the trunk. Only where the skin lies even: in the armpit, past capEnd, it is pulled to three times its width.
constexpr float capEdge=.03f,capTop=0,capEnd=.205f;           // across the arm, and along it from the neck
void shoulder(std::vector<Fit>& l,U arm) {
    if(!lines) return;
    for(size_t i=0,n=l.size();i<n;i++) {
        Fit f=l[i];if(f.sheet!=4 || f.pieces!=2) continue;
        f.lo=float(arm)+capEdge;f.hi=float(arm)+1-capEdge;f.up=capTop;f.down=capEnd;f.cap=true;
        const float d=f.m[0]*f.m[3]-f.m[1]*f.m[2];float p[4]={99,-99,99,-99},q[4]={99,-99,99,-99}; // the picture's reach on the sheet, the shoulder's on the picture
        for(int c=0;c<4;c++) {
            const float a=float(c&1)-f.m[4],b=float(c>>1)-f.m[5],u=(a*f.m[3]-b*f.m[2])/d,v=(b*f.m[0]-a*f.m[1])/d,U_=c&1?f.hi:f.lo,V_=c>>1?capEnd:capTop,
                        A=U_*f.m[0]+V_*f.m[2]+f.m[4],B=U_*f.m[1]+V_*f.m[3]+f.m[5];
            p[0]=std::min(p[0],u);p[1]=std::max(p[1],u);p[2]=std::min(p[2],v);p[3]=std::max(p[3],v);q[0]=std::min(q[0],A);q[1]=std::max(q[1],A);q[2]=std::min(q[2],B);q[3]=std::max(q[3],B);
        }
        if(p[0]<f.hi && p[1]>f.lo && p[2]<capEnd && p[3]>capTop && q[0]<1 && q[1]>0 && q[2]<1 && q[3]>0) l.push_back(f);
    }
}
constexpr float legsMeet=.004f;                               // the inside of a leg lies up to this far in the other one's half of the sheet
// A picture put on one leg stays there, however wide: only one near the middle, or above where the legs part, lies over both. -1: both, 0 and 1: the half of the sheet.
int oneLeg(const View& v,const Worn& t) {
    const int y=std::min(int(std::floor(t.y*float(v.gw))),v.gh-1);
    if(y<0 || std::fabs(t.x-.5f)<.07f || v.cells[size_t(y*v.gw+v.gw/2)].piece) return -1;
    for(int c=v.gw/2;c<y*v.gw;c+=v.gw) if(v.cells[size_t(c)].piece) return t.x>.5f; // the gap between the legs has the body over it
    return -1;
}
// Below the crotch a picture goes on the legs' own sheet, one that reaches higher stays on the sheet it shares with the trunk. Either is cut open somewhere: what reaches past the cut goes on
// from the other edge. The game has few places for the legs on the trunk's sheets, so only where the picture has lines there.
constexpr float legTurn=.679f,legTop=1.15f,legEnd=2.2f,ownTurn=.46f; // once round the leg; along it from the crotch to the ankle
template<class L> void oneLegParts(std::vector<Fit>& out,Fit f,const View& v,const Worn& t,int leg,const L& local) {
    f.pieces=4;const size_t i=size_t(&v-views.data());static const Legs none;const Legs& legs=i<legsRound.size()?legsRound[i]:none;const Picture* p=find(t.key);
    auto at_=[](const Fit& g,float a,float b,float& u,float& w) {const float d=g.m[0]*g.m[3]-g.m[1]*g.m[2];a-=g.m[4];b-=g.m[5];u=(a*g.m[3]-b*g.m[2])/d;w=(b*g.m[0]-a*g.m[1])/d;};
    auto lines_=[&](auto in) {int n=0;for(int j=0;j<small*small;j++) if(!p || p->tiny[size_t(j)*4+3]>=40) n+=in((float(j%small)+.5f)/float(small),(float(j/small)+.5f)/float(small));return n>=6;};
    auto over=[&](const Fit& g,auto in) {return lines_([&](float a,float b) {float u,w;at_(g,a,b,u,w);return in(u,w);});};
    auto move=[&](const std::vector<Cell>& cells,float round) {             // the same place on another sheet
        float mid=0,near_=9;Sums s;double miss;float m[6],a,b;
        for(int c=0;c<int(cells.size());c++) if(const Cell& k=cells[size_t(c)];k.piece && local(c,a,b)) if(const float d=std::hypot(a-.5f,b-.5f);d<near_) {near_=d;mid=k.u;}
        for(int c=0;c<int(cells.size());c++) if(Cell k=cells[size_t(c)];k.piece && local(c,a,b)) {
            k.u-=round*std::round((k.u-mid)/round);           // across the cut the leg goes on
            s.n++;s.u+=k.u;s.v+=k.v;s.uu+=k.u*k.u;s.uv+=k.u*k.v;s.vv+=k.v*k.v;s.a+=a;s.b+=b;s.ua+=k.u*a;s.va+=k.v*a;s.ub+=k.u*b;s.vb+=k.v*b;s.aa+=a*a;s.bb+=b*b;}
        if(s.n<12 || !solve(s,m,miss)) return false;
        memcpy(f.m,m,sizeof m);return true;
    };
    const bool right=(leg==1)==(f.sheet==2);float lo,hi,turn,top,end;
    const bool thigh=lines_([&](float a,float b) {             // on skin the legs' own sheet does not have, above the knee
        const float co=std::cos(t.turn),si=std::sin(t.turn),x=(a-.5f)*t.w,y=(b-.5f)*t.h;const int X=int(std::floor((t.x+x*co-y*si)*float(v.gw))),Y=int(std::floor((t.y+x*si+y*co)*float(v.gw)));
        if(X<0 || X>=v.gw || Y<0 || Y>=v.gh) return false;
        const size_t c=size_t(Y*v.gw+X);const Cell& k=v.cells[c];return k.piece && (k.piece!=3 || ((k.u>=.5f)==(leg==1) && k.v<1.6f && !(c<legs.own.size() && legs.own[c].piece)));});
    if(!thigh && move(legs.own,ownTurn)) {
        f.sheet=4;turn=ownTurn;top=ownTop;end=ownEnd;lo=right?1.25f:.25f;hi=lo+.5f;f.up=top;
    } else {
        if(f.sheet==3) {
            const float l=leg?.5f:0;Fit g=f;(leg?g.lo:g.hi)=leg?.5f+legsMeet:.5f-legsMeet;
            if(!over(f,[&](float u,float w){return w>1.2f && w<2 && (u<l || u>l+.5f);}) || !move(legs.front,legTurn)) {out.push_back(g);return;}
            f.sheet=2;
        }
        turn=legTurn;top=legTop;end=legEnd;lo=right?.5f+legsMeet:-.2f;hi=right?1.2f:.5f-legsMeet;
    }
    float mid,w_;at_(f,.5f,.5f,mid,w_);
    f.lo=std::max(lo,mid-turn/2);f.hi=std::min(hi,mid+turn/2);if(f.lo<f.hi) out.push_back(f); // its two ends meet across the leg from its middle
    for(float k:{-turn,turn}) {
        Fit g=f;g.m[4]+=k*f.m[0];g.m[5]+=k*f.m[1];g.lo=std::max(lo,mid-turn/2-k);g.hi=std::min(hi,mid+turn/2-k);g.up=top;g.more=true;
        if(g.lo<g.hi && over(g,[&](float u,float w){return u>g.lo && u<g.hi && w>top && w<end;})) out.push_back(g);
    }
}
std::vector<Fit> fit(const View& v,const Worn& t) {
    const int leg=oneLeg(v,t);
    struct Part { Sums s; U sheet,tile; int seen[4]; float m[6],off=99; };
    std::vector<Fit> out;
    for(float grow:{1.f,1.6f,2.6f,4.f,8.f}) {                 // a tiny one takes its neighbourhood's slope
        std::vector<Part> parts;
        std::vector<char> done(v.cells.size());
        std::vector<int> todo;
        auto local=[&](int c,float& a,float& b) {if(leg>=0 && v.cells[c].piece==3 && (v.cells[c].u>=.5f)!=(leg==1)) return false;inside(t,(float(c%v.gw)+.5f)/float(v.gw),(float(c/v.gw)+.5f)/float(v.gw),a,b);return std::fabs(a-.5f)<=.5f*grow && std::fabs(b-.5f)<=.5f*grow;};
        double all=0;
        for(int c=0;c<int(v.cells.size());c++) {
            float a,b;
            if(done[c] || !v.cells[c].piece || !local(c,a,b)) continue;
            Part p{};p.sheet=v.cells[c].sheet;p.tile=v.cells[c].tile;
            todo.assign(1,c);done[c]=1;
            while(!todo.empty()) {                            // one unbroken piece of skin
                const int q=todo.back();todo.pop_back();const Cell& k=v.cells[q];local(q,a,b);
                Sums& s=p.s;s.n++;s.u+=k.u;s.v+=k.v;s.uu+=k.u*k.u;s.uv+=k.u*k.v;s.vv+=k.v*k.v;s.a+=a;s.b+=b;
                s.ua+=k.u*a;s.va+=k.v*a;s.ub+=k.u*b;s.vb+=k.v*b;s.aa+=a*a;s.bb+=b*b;p.seen[k.piece]++;p.off=std::min(p.off,std::hypot(a-.5f,b-.5f));
                const int x=q%v.gw;
                for(int n:{x?q-1:-1,x+1<v.gw?q+1:-1,q-v.gw,q+v.gw}) {
                    if(n<0 || n>=int(v.cells.size()) || done[n]) continue;
                    const Cell& o=v.cells[n];
                    if(o.piece && o.sheet==k.sheet && o.tile==k.tile && std::fabs(o.u-k.u)<.12f && std::fabs(o.v-k.v)<.12f && local(n,a,b)) {done[n]=1;todo.push_back(n);}
                }
            }
            all+=p.s.n;parts.push_back(p);
        }
        std::sort(parts.begin(),parts.end(),[](auto& a,auto& b){return a.s.n>b.s.n;});
        // The arms' view has four sides of arms next to each other: only the one the middle is on, the rest of that arm comes with it.
        if(!parts.empty() && parts[0].sheet==4 && parts[0].seen[2]) {
            std::sort(parts.begin(),parts.end(),[](auto& a,auto& b){return a.off<b.off;});
            const U arm=parts[0].tile;double m_;               // a scrap of a hand is too little to tell: the next one of that arm, or a wider look
            const auto one=std::find_if(parts.begin(),parts.end(),[&](Part& p){return p.sheet==4 && p.tile==arm && p.s.n>=12 && solve(p.s,p.m,m_);});
            if(one==parts.end()) continue;
            parts={Part(*one)};all=parts[0].s.n;
        }
        std::vector<Part> joined;                             // both legs lie on one sheet: one matrix does if it fits both
        double miss;
        for(Part& p:parts) {
            if(p.s.n<all*.03) continue;
            bool in=false;
            for(Part& j:joined) {
                if(j.sheet!=p.sheet || j.tile!=p.tile) continue;
                Sums s=j.s;double *x=&s.n;const double* y=&p.s.n;for(size_t i=0;i<sizeof(Sums)/8;i++) x[i]+=y[i];
                float m[6];
                if((in=solve(s,m,miss) && miss<.06*grow)) {j.s=s;for(int i=0;i<4;i++) j.seen[i]+=p.seen[i];break;}
            }
            if(!in && solve(p.s,p.m,miss)) joined.push_back(p);
        }
        // Every sheet covers nearly the whole trunk: a second one would show the picture there once more, a little aside. The one with the most of it stays.
        double on_sheet[5]{};for(const Part& p:joined) on_sheet[p.sheet]+=p.s.n;
        const U most=U(std::max_element(on_sheet,on_sheet+5)-on_sheet);std::erase_if(joined,[&](const Part& p){return p.sheet!=most;});
        for(Part& p:joined) {
            Fit f{p.sheet,0,{}};
            if(!solve(p.s,f.m,miss)) continue;
            for(int i=1;i<4;i++) if(p.seen[i]>p.s.n*.02) f.pieces|=1u<<(i-1);
            if(lines && f.pieces==4 && leg<0 && joined.size()>1) (p.s.u<p.s.n*.5?f.hi:f.lo)=.5f; // each leg its own: they meet in the middle of the sheet
            // The legs' views end at the hips: a picture over the edge goes on on the next piece wherever its sheet does.
            for(const Joint& j:meets) if(j.sheet==f.sheet && j.pieces&f.pieces && j.u>=f.lo && j.u<f.hi) {
                const float a=j.u*f.m[0]+j.v*f.m[2]+f.m[4],b=j.u*f.m[1]+j.v*f.m[3]+f.m[5];if(a>=0 && a<1 && b>=0 && b<1) f.pieces|=j.pieces;
            }
            // On the trunk there is no such middle: there it goes on whole, as a part of its own.
            if(lines && leg>=0 && f.pieces&4) {
                if(f.pieces!=4) {out.push_back(f);out.back().pieces&=~4u;f.pieces=4;}
                oneLegParts(out,f,v,t,leg,local);continue;
            }
            out.push_back(f);
        }
        if(!out.empty() && (all>=12 || grow==8)) {round_(out,joined[0].tile);shoulder(out,joined[0].tile);return out;}
        out.clear();
    }
    return out;
}

// --- the borrowed tattoos' records: the picture each draws and its place ---
struct Frame { Q at; U k; }; // where the game keeps a place's frame, k: which of the slot's places
struct Ink3 { U ink[3]; float op; };
struct Slot { std::vector<Q> pics,places; std::vector<Frame> frames; std::vector<Ink3> inks; bool plainPic=true,sold=false; bool ready() const {return !pics.empty();} } slots[slotCount];
const Stock& own1() {for(auto& s:stock) if(s.item==first) return s;return stock[0];} // seen in the game drawing a picture in its own colours
// k: at the picture's key
bool isPicture(const uint8_t* k,const Stock& s) {
    const Q p=Q(k);
    for(int i=1;i<=4;i++) if(at<Q>(p-8*i)) return false;
    return at<U>(p,0x24)==s.flags && close(at<float>(p,0x30),s.a) && close(at<float>(p,0x34),s.b);
}
constexpr int cell[6]={0,1,4,5,8,9};
bool isPlace(const uint8_t* k,const Stock& s) {
    if(at<U>(Q(k),0xD4)!=s.sheet) return false;
    for(int i=0;i<6;i++) if(!close(at<float>(Q(k),0xD8+4*size_t(cell[i])),s.m[i])) return false;
    return at<float>(Q(k),0xD8+40)==1;
}
// The game draws a tattoo only inside its frame, a part of the skin's plain layout: 12 numbers 0x20 after the head of the record the place belongs to.
constexpr int corner[4]={0,5,8,9};
constexpr float all_[4]={1,1,0,0};                             // the whole skin; many of the game's own have it
// On the arms' sheet the trunk lies stretched over the same places. In the plain layout of the torso both arms end above .414 and the trunk begins below: an arm's tattoo gets that frame.
constexpr float armEnd=.414f, arms_[4]={1,1/armEnd,0,0}, trunk_[4]={1,1/(1-armEnd),0,-armEnd/(1-armEnd)};
// Three also have four lines on the sheet (0x207EEC03 of the place) past which nothing is drawn: a tattoo on the cheek came out cut. They are never taken; one worn from before moves.
bool narrow(int i) {const U u=stock[i].item;return u==0xF1E7BB75 || u==0x630F688D || u==0xA542E5E3;}
// The four lines at 0x48 of a place, from corner to corner of what may be drawn on; nearly all of the game's have none.
constexpr float endless=3.40282347e38f, noLines[4]={0,endless,endless,endless};
bool lined(int i) {return !narrow(i);}                      // those that get lines of ours
const float* window(int i,const Fit* part) {return part && part->cap?trunk_:stock[i].sheet==4 && stock[i].pieces==2?arms_:all_;}
Q head(U place) {return Q(place)<<32|14;}
bool isFrame(const uint8_t* k,const float* m) {
    for(int i=0;i<12;i++) {float v=i==10?1.f:0.f;for(int c=0;c<4;c++) if(corner[c]==i) v=m[c];if(!close(at<float>(Q(k),0x20+4*size_t(i)),v)) return false;}
    return true;
}
bool whole(int i) { // it can be drawn anywhere on the skin
    for(U k=0;k<stock[i].places;k++) if(memcmp(stock[i].frames[k].m,all_,16) && std::none_of(slots[i].frames.begin(),slots[i].frames.end(),[&](auto& f){return f.k==k;})) return false;
    return true;
}
constexpr Q from=0x100000000, to=0x140000000;                 // the game's resident data
int search() { // how many slots can be used
    constexpr size_t step=1<<20,edge=0x140;
    for(Slot& s:slots) s={};
    lines=true;
    auto hash=[](Q k){return size_t(k*0x9E3779B97F4A7C15>>48);};
    std::vector<uint8_t> b(step+2*edge),here(65536);
    for(auto& s:stock) {here[hash(s.key)]=1;for(U k=0;k<s.places;k++) here[hash(head(s.frames[k].place))]=1;}
    MEMORY_BASIC_INFORMATION m;
    for(Q a=from;a<to && VirtualQuery(reinterpret_cast<void*>(a),&m,sizeof m);a=Q(m.BaseAddress)+m.RegionSize) {
        if(m.State!=MEM_COMMIT || m.Type==MEM_IMAGE || (m.Protect&(PAGE_GUARD|PAGE_NOACCESS))) continue;
        const Q start=Q(m.BaseAddress),end=start+m.RegionSize;
        for(Q p=start;p<end;p+=step) {
            // a margin on both sides, so that a record is always seen whole
            const Q lo=p-start<edge?start:p-edge, hi=std::min(end,p+step+edge);SIZE_T got{};
            if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(lo),b.data(),hi-lo,&got) || got!=hi-lo) continue;
            for(Q q=p;q<std::min(end,p+step);q+=8) {
                const size_t o=q-lo;const Q k=at<Q>(Q(&b[o]));
                if(!k || !here[hash(k)]) continue;
                for(int i=0;i<slotCount;i++) {
                    for(U j=0;j<stock[i].places;j++) if(head(stock[i].frames[j].place)==k && o+0x50<=got && isFrame(&b[o],stock[i].frames[j].m)) slots[i].frames.push_back({q,j});
                    if(stock[i].key!=k) continue;
                    if(o>=0x20 && o+0x38<=got && isPicture(&b[o],stock[i])) {
                        slots[i].pics.push_back(q);slots[i].plainPic&=!memcmp(&b[o+8],stock[i].tint,28);
                    } else if(o+0x108<=got && isPlace(&b[o],stock[i])) {
                        slots[i].places.push_back(q);
                        if(lined(i)) for(int l=0;l<4;l++) lines&=!memcmp(&b[o+0x48+16*size_t(l)],noLines,16);
                        Ink3 own;memcpy(own.ink,&b[o+0x3C],12);own.op=at<float>(Q(&b[o]),0xCC);slots[i].inks.push_back(own); // each place's own colours: the two of one tattoo may differ a little
                    }
                    break;
                }
            }
        }
    }
    int n=0;
    for(int i=0;i<slotCount;i++) if(slots[i].pics.size()==1 && slots[i].places.size()>=stock[i].places && slots[i].places.size()<=4*stock[i].places) n++; else slots[i]={};
    return n;
}
// A page is made writable once and stays so. Asking about it each time walks the whole of the game's huge region: that froze the game for a moment.
std::vector<Q> pages;
bool openPage(Q p) {
    DWORD old{};
    if(std::find(pages.begin(),pages.end(),p>>12)!=pages.end()) return true;
    if(!VirtualProtect(reinterpret_cast<void*>(p),1,PAGE_READWRITE,&old)) return false;
    pages.push_back(p>>12);return true;
}
bool put(Q p,const void* v,size_t n) {
    if(!openPage(p) || !openPage(p+n-1)) return false;
    __try {memcpy(reinterpret_cast<void*>(p),v,n);return true;} __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}
// Most of the game's tattoos are masks the game colours itself; a borrowed one gets the look of one drawn in its own colours.
std::vector<int> veiled;                                      // slots that show nothing for now, see veil()
std::mutex spareLock;std::vector<std::pair<Q,Q>> spareOf;       // a picture that came while the game runs, and the spare one of the game's list that shows it till the next start
Q inGame(Q key) {std::lock_guard g(spareLock);for(auto& p:spareOf) if(p.first==key) return p.second;return key;}
bool write(int i,Q key,const float* m,const Stock& like,const Fit* part=nullptr,int fade=0) {
    key=inGame(key);
    std::erase(veiled,i);
    const Slot& s=slots[i];bool ok=s.ready();const float op=like.op*float(100-fade)/100;
    for(Q p:s.pics) {
        ok&=put(p,&key,8) && put(p+0x24,&like.flags,4) && put(p+0x30,&like.a,8);
        if(s.plainPic) ok&=put(p+8,like.tint,28);
    }
    for(size_t n=0;n<s.places.size();n++) {
        const Q p=s.places[n];const bool back=key==stock[i].key;
        for(int c=0;c<6;c+=2) ok&=put(p+0xD8+4*size_t(cell[c]),m+c,8);
        if(lined(i) && lines) {
            const float a=part?part->lo:0,b=part?part->hi:0,c=part?part->up:0,d=part?part->down:0,q[4][4]={{b,c,a,c},{b,d,b,c},{a,d,b,d},{a,c,a,d}};
            for(int l=0;l<4;l++) ok&=put(p+0x48+16*size_t(l),part && (part->hi<99 || part->lo>-99)?q[l]:noLines,16);
        }
        ok&=put(p,&key,8);
        ok&=put(p+0x3C,back?s.inks[n].ink:like.ink,12) && put(p+0xCC,back?&s.inks[n].op:&op,4);
    }
    for(const Frame& f:s.frames) {const float* v=key==stock[i].key?stock[i].frames[f.k].m:window(i,part);for(int c=0;c<4;c++) ok&=put(f.at+0x20+4*size_t(corner[c]),v+c,4);}
    return ok;
}
void giveBack(int i) {write(i,stock[i].key,stock[i].m,stock[i]);}

// The tattoos the two studios sell; others are borrowed first. The catalog's shape is the one all_salons.cpp walks.
struct Node { U key,kind; Q flags,sw; Node** kids; Q kidCount; const U* items; Q itemCount; };
struct Shop { Q key; Node** nodes; Q nodeCount; const U* items; Q itemCount; };
void sell(const U* items,Q n) {for(n&=0xFFFF;n;n--,items+=6) for(int i=0;i<slotCount;i++) if(stock[i].item==*items) slots[i].sold=true;}
void walk(Node* const* v,Q n,int depth) {
    for(n&=0xFFFF;n && depth<16;n--,v++) {sell((*v)->items,(*v)->itemCount);walk((*v)->kids,(*v)->kidCount,depth+1);}
}
bool readShops() {
    __try {
        const Q c=at<Q>(base,catalogRva);if(!c) return false;
        auto s=at<const Shop*>(c,0x10);int n=0;
        for(U i=at<uint16_t>(c,0x18);i;i--,s++) if(U(s->key)==0x5552F91C || U(s->key)==0x3C360116) {sell(s->items,s->itemCount);walk(s->nodes,s->nodeCount,0);n++;}
        return n==2;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}

// --- the look of Lucia or Jason ---
struct Look { U handle,n,part[2000]; bool has(U item) const {for(U i=0;i<n;i++) if(part[i]==item) return true;return false;} } now_,seen,theirs;                                          // theirs: of the other one
bool readLook(Look& l,int who=me) {
    l.n=0;
    __try {
        Q person=at<Q>(base,peopleRva);
        for(U i=at<uint16_t>(base,peopleRva+8);i;i--,person+=0x948) {
            if(at<U>(person)!=people[who]) continue;
            const Q sets=at<Q>(person,0x10);
            for(U j=0,m=at<uint16_t>(person,0x18);j<m;j++) {
                if(at<U>(sets,j*16)!=look) continue;
                l.handle=at<U>(sets,j*16+4);
                if((l.handle&0xFFFF)==0xFFFF) return false;
                const Q set=base+setsRva+Q(l.handle&0xFFFF)*0x80;
                const U n=at<U>(set,0x4C);
                if(at<uint16_t>(set,0x78)!=l.handle>>16 || n<20 || n>2000) return false;
                const Q parts=at<Q>(set,0x50);
                for(U k=0;k<n;k++) l.part[k]=at<U>(parts,k*8);
                l.n=n;return true;
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}
void show() {
    auto lock=reinterpret_cast<void*>(base+nativeLockRva);
    fn<void(*)(void*)>(enterRva)(lock);
    __try {fn<void(*)(U)>(showRva)(people[me]);} __except(EXCEPTION_EXECUTE_HANDLER) {}
    fn<void(*)(void*)>(leaveRva)(lock);
}
bool wear(U handle,U item,bool on) {
    vise_native_ctx_v1 c{};c.size=sizeof c;
    c.args[0]=handle;c.args[1]=on?Q(fresh)<<32|item:Q(item);c.arg_count=2;
    return api->invoke_native(api->ctx,on?nInsert:nRemove,&c)==VISE_OK;
}

// --- the person: the game does not always dress her or him anew after a change of the look, so it is checked and done here ---
// The natives and their order are those of outfit_toggle.cpp.
constexpr Q playerId=0x6471F11FF69D8A77, partnerId=0xDA47D31E9BE29968, exists=0xD1F0E9882BD42914, modelOf=0x6DEF2C9A2589560C,
            allocSet=0xF3C87E2F9F2FF6B1, freeSet=0x8D7FC24751107432, wornBy=0xB50C7619AE6B8700,
            askFor=0xAFA09F8BEEEE7FB7, hasLoaded=0xFCB8DFE9665755DB, putOn=0x33E80177B03DA5B6;
Q loadSet{},itemAt{};                                         // found by name
struct Pair { Q lo{},hi{}; };
Pair ask(Q op,std::initializer_list<Q> a={},Pair none={}) {
    vise_native_ctx_v1 c{};c.size=sizeof c;for(Q v:a) c.args[c.arg_count++]=v;
    if(api->invoke_native(api->ctx,op,&c)!=VISE_OK || !c.return_count) return none;
    return {c.returns[0],c.return_count>1?c.returns[1]:0};
}
bool yes(Q op,std::initializer_list<Q> a) {return (ask(op,a).lo&255)!=0;}
bool her(Pair& p) { // of `me`: the one played or the one along
    for(Q id:{playerId,partnerId}) {p=ask(id);if((p.lo|p.hi) && yes(exists,{p.lo,p.hi}) && U(ask(modelOf,{p.lo,p.hi}).lo)==models[me]) return true;}
    return false;
}
int played() { // 1 Jason; while it cannot be told, as before
    static int last=0;const Pair p=ask(playerId);
    if((p.lo|p.hi) && yes(exists,{p.lo,p.hi})) {const U m=U(ask(modelOf,{p.lo,p.hi}).lo);for(int i=0;i<2;i++) if(m==models[i]) last=i;}
    return last;
}
std::vector<U> body_;                                         // items she wears, as last read
U readHer(const Pair& p) { // a copy of all she wears, to be freed by the caller; 0: not to be had now
    if(!loadSet || !itemAt) return 0;
    const U set=U(ask(allocSet).lo);
    if(!set || (set&0xFFFF)==0xFFFF) return 0;
    std::vector<U> l;
    if(yes(wornBy,{p.lo,p.hi,set})) for(U i=0;i<512;i++) {
        const Q v=ask(itemAt,{set,i},{~Q(0),0}).lo;
        if(v==~Q(0)) break;
        if(!v) {if(l.empty()) break;body_=std::move(l);return set;}
        l.push_back(U(v));
    }
    ask(freeSet,{set});return 0;
}
bool onHer(U item) {return std::find(body_.begin(),body_.end(),item)!=body_.end();}
std::vector<char> painted(slotCount);                         // places given another picture while on her: the game keeps the old one on the skin until she has been without the item once

// --- what is worn; only the game's script thread gets here ---
struct Put { Worn t; std::vector<int> slots; };
std::vector<Put> on;
std::vector<Worn> want, saved;
std::vector<std::string> unknown;                             // saved ones whose picture is gone: kept in the file in case it returns
std::vector<std::vector<int>> places;                         // the slots each saved one had, read from the file
std::vector<U> ours;                                          // items borrowed now or before: worn ones of these may be taken off
std::vector<int> later;                                       // slots to put on when `again` comes
Q again{};
std::vector<U> once;                                          // every item borrowed since the start, and those of the file
Q dressFrom{},dressTill{},dressEnd{};U dressSet{};Pair dressAsk{};int dressed{};
Q steady{},redone{};int tries{};bool started{},calm{};           // calm: the look has been as it should since the load
std::vector<std::vector<Worn>> past;                          // the list before each change, for the step back; stays when the editor closes
// All of the above is of one person; the other one's waits here.
struct Rest {
    std::vector<Put> on;std::vector<Worn> want,saved;std::vector<std::string> unknown;std::vector<std::vector<int>> places;std::vector<U> ours,once;std::vector<int> later;std::vector<std::vector<Worn>> past;
    Q again,dressFrom,dressTill,dressEnd,steady,redone;U dressSet;Pair dressAsk;int dressed,tries;bool started,calm;Look seen;
} rest{};
void as(int who) {
    if(who==me) return;
    me=who;auto x=[](auto& a,auto& b){std::swap(a,b);};
    x(on,rest.on);x(want,rest.want);x(saved,rest.saved);x(unknown,rest.unknown);x(places,rest.places);x(ours,rest.ours);x(once,rest.once);x(later,rest.later);x(past,rest.past);
    x(again,rest.again);x(dressFrom,rest.dressFrom);x(dressTill,rest.dressTill);x(dressEnd,rest.dressEnd);x(steady,rest.steady);x(redone,rest.redone);x(dressSet,rest.dressSet);x(dressAsk,rest.dressAsk);x(dressed,rest.dressed);x(tries,rest.tries);x(started,rest.started);x(calm,rest.calm);x(seen,rest.seen);
}
std::atomic<float> panelX{},panelY{};                         // how far the menu was moved from its first place, in its own units
void endDress() {if(dressSet) ask(freeSet,{dressSet});dressSet=0;dressAsk={};}
void watchHer(Q now) {endDress();dressFrom=now+900;dressTill=now+60000;dressed=0;} // the game's own change of clothes goes first
const char* shortage="";                                      // for the editor
bool isOurs(U item) {return std::find(ours.begin(),ours.end(),item)!=ours.end();}
bool inUse(int i,const std::vector<Put>& l=on) {for(auto& p:l) if(std::find(p.slots.begin(),p.slots.end(),i)!=p.slots.end()) return true;return false;}
void keepOne(FILE* f) {
    const char* const who=me?"jason ":"";                      // a version before 0.5.3 passes over his lines
    // Once borrowed, always remembered: any older save may still have it. One that is bought for real goes from the list in bought().
    for(auto& w:saved) {
        fprintf(f,"%stattoo %016llX %d %.5f %.5f %.5f %.5f %.5f",who,w.key,w.view,w.x,w.y,w.w,w.h,w.turn);
        if(w.off) fputs(" off",f);                            // a version before 0.6 puts it on
        for(auto& o:on) if(o.t==w) {for(int i:o.slots) fprintf(f," %08X",stock[i].item);break;} // for early()
        if(w.grey || w.fade) fprintf(f," look %d %d",int(w.grey),w.fade); // the last: a version before 1.0.8 stops reading here
        fputc('\n',f);
    }
    for(auto& l:unknown) fprintf(f,"%s%s\n",who,l.c_str());
    for(U i:ours) fprintf(f,"%sborrowed %08X\n",who,i);
}
void keep() {
    const std::wstring p=own(L"my_tattoo_worn.txt"),t=p+L".new";FILE* const f=openFile(t,L"w");
    if(!f) {note("the tattoos could not be saved to the file",VISE_LOG_WARN);return;}
    const int was=me;for(int i:{0,1}) {as(i);keepOne(f);}as(was);
    fprintf(f,"panel %.1f %.1f\nlang %s\nlive %d\n",panelX.load(),panelY.load(),english?"en":"ru",int(beside));
    bool ok=!ferror(f);ok&=!fclose(f);
    for(int k=0;ok && !MoveFileExW(t.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING);k++) {ok=k<10;Sleep(15);}
    if(!ok) note("the tattoos could not be saved to the file",VISE_LOG_WARN);
}
bool sane(const Worn& w) {
    return find(w.key) && w.view>=0 && w.view<int(views.size()) && within(w.x,-1,2) && within(w.y,-1,3) && within(w.w,.005f,4) && within(w.h,.005f,4) && within(w.turn,-7,7);
}
// Whole-body tattoos had no picture for the head before 1.0.4: where all the rest of one is worn, that comes too.
void headToo() {
    for(const Item& t:shelf) if(t.set && !pictures[size_t(t.pics[0])].whole.empty()) {
        const Picture* head_=nullptr;size_t last=0,n=0;
        for(int i:t.pics) {
            const Picture& p=pictures[size_t(i)];const auto o=std::find_if(saved.begin(),saved.end(),[&](const Worn& w){return w.key==p.key;});
            if(o!=saved.end()) {n++;last=std::max(last,size_t(o-saved.begin()));} else if(p.view==5) head_=&p;
        }
        if(!head_ || !n || n+1!=t.pics.size() || saved.size()>=mostWorn) continue;
        Worn w{head_->key,head_->view,head_->x,head_->y,head_->w,head_->h,0};w.off=saved[last].off;w.grey=saved[last].grey;w.fade=saved[last].fade;
        saved.insert(saved.begin()+std::ptrdiff_t(last)+1,w);places.insert(places.begin()+std::ptrdiff_t(last)+1,std::vector<int>{});
    }
}
void loadWorn() {
    char line[400];for(int i:{1,0}) {as(i);saved.clear();ours.clear();unknown.clear();places.clear();}
    FILE* const f=openFile(own(L"my_tattoo_worn.txt"),L"r");
    if(!f) {
        // Coming from 0.2: its one borrowed tattoo may be in the save.
        if(GetFileAttributesW(own(L"my_tattoo_spot.txt").c_str())!=INVALID_FILE_ATTRIBUTES) ours.push_back(first);
        return;
    }
    while(fgets(line,sizeof line,f)) {
        Worn w{};U u;int end=0;const bool his=!strncmp(line,"jason ",6);char* l=line+(his?6:0);float x,y;as(his);
        if(sscanf_s(l,"panel %f %f",&x,&y)==2) {if(within(x,-9999,9999) && within(y,-9999,9999)) {panelX=x;panelY=y;}}
        else if(!strncmp(l,"lang ",5)) english=!strncmp(l+5,"en",2);
        else if(!strncmp(l,"live ",5)) beside=l[5]!='0';
        else if(sscanf_s(l,"borrowed %x",&u)==1) {if(!isOurs(u)) for(auto& s:stock) if(s.item==u) ours.push_back(u);}
        else if(sscanf_s(l,"tattoo %llx %d %f %f %f %f %f%n",&w.key,&w.view,&w.x,&w.y,&w.w,&w.h,&w.turn,&end)==7) {
            if(saved.size()<mostWorn && sane(w)) {
                w.off=!strncmp(l+end," off",4);
                if(int g,a;const char* s=strstr(l+end," look ")) if(sscanf_s(s," look %d %d",&g,&a)==2) {w.grey=g==1;w.fade=std::clamp(a,0,fadeMost);}
                saved.push_back(w);places.emplace_back();
                for(int n=0;sscanf_s(l+end,"%x%n",&u,&n)==1;end+=n) for(int i=0;i<slotCount;i++) if(stock[i].item==u) places.back().push_back(i);
            }
            else if(!find(w.key) && unknown.size()<50) {l[strcspn(l,"\r\n")]=0;unknown.push_back(l);}
        }
    }
    fclose(f);arrange();for(int i:{1,0}) {as(i);headToo();once=ours;}
}
// A saved game has the borrowed tattoos in it. They get their pictures before she is there, else she comes in with the game's own.
void early() {
    Pair her_;if(her(her_)) return;                           // too late, she gets other places as usual
    for(size_t w=0;w<saved.size();w++) {
        Put p{saved[w],{}};bool ok=!places[w].empty();
        const auto fs=fit(views[size_t(saved[w].view)],saved[w]);
        size_t k=0;                                           // one after the other as apply() took them
        for(const Fit& f:fs) for(U left=f.pieces;ok && left;) {
            ok=k<places[w].size();if(!ok) break;
            const int i=places[w][k++];
            ok=stock[i].sheet==f.sheet && stock[i].pieces&left && !narrow(i) && slots[i].ready() && isOurs(stock[i].item) && !inUse(i) && !inUse(i,rest.on) && std::count(places[w].begin(),places[w].end(),i)==1;
            if(ok) {left&=~stock[i].pieces;ok=write(i,picOf(saved[w]),f.m,own1(),&f,saved[w].fade);p.slots.push_back(i);}
        }
        ok=ok && k==places[w].size();
        if(ok) on.push_back(std::move(p)); else for(int i:p.slots) giveBack(i);
    }
}
// What was borrowed once and is not in use may still be in the save about to be loaded: until it is taken off it shows nothing instead of the game's picture.
Q veilTill{},veilFor=20000;
void veil() {
    if(pictures.empty()) return;
    constexpr float away[6]={1,0,0,1,50,50};                  // far outside of the picture, whose edge is clear
    const int was=me;veilTill=0;
    for(int p:{1,0}) {as(p);for(int i=0;i<slotCount;i++)
        if(slots[i].ready() && isOurs(stock[i].item) && !inUse(i) && !inUse(i,rest.on) && std::find(veiled.begin(),veiled.end(),i)==veiled.end() && write(i,pictures[0].key,away,own1())) veiled.push_back(i);}
    as(was);
}
void unveil(Q now) { // the salon needs them back
    if(veiled.empty() || !veilTill || now<veilTill || dressSet || rest.dressSet) return;
    static Look l[2];const int was=me;const auto all=veiled;
    for(int p:{1,0}) readLook(l[p],p);
    for(int i:all) {bool stays=false;for(int p:{1,0}) {as(p);stays|=l[p].has(stock[i].item) && isOurs(stock[i].item);}if(!stays) giveBack(i);}
    as(was);
}
// One of the once borrowed that appears while playing, with all of the player's own still there, was bought in a salon.
// A load may put back what was just taken off, and an outfit brings several at once: those were not bought.
void bought() {
    if(!calm || std::count_if(ours.begin(),ours.end(),[](U u){if(!now_.has(u)) return false;for(int i=0;i<slotCount;i++) if(stock[i].item==u && inUse(i)) return false;return true;})!=1) return;
    for(auto& p:on) for(int i:p.slots) if(!now_.has(stock[i].item)) return;
    if(std::erase_if(ours,[](U u){for(int i=0;i<slotCount;i++) if(stock[i].item==u) {
        if(!slots[i].sold || inUse(i) || !now_.has(u)) return false;
        if(std::find(veiled.begin(),veiled.end(),i)!=veiled.end()) giveBack(i);
        return true;
    }return false;})) {note("a tattoo bought in the salon is the player's own from now on");keep();}
}
bool nobody() {const Pair p=ask(playerId);return !(p.lo|p.hi) || !yes(exists,{p.lo,p.hi});} // a loading screen or the main menu
bool held() { // the pictures given early are still there after the load
    for(auto& p:on) if(const Q k=inGame(picOf(p.t))) for(int i:p.slots) for(auto* v:{&slots[i].pics,&slots[i].places}) for(Q a:*v) {
        __try {if(at<Q>(a)!=k) return false;} __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
    }
    return true;
}
// Free slots of a sheet that cover the pieces. One worn right now is the last choice: the same item needs two rebuilds to change.
std::vector<int> take(U sheet,U pieces,const std::vector<char>& busy) {
    std::vector<int> out;
    while(pieces) {
        int best=-1,cost=1<<30;
        for(int i=0;i<slotCount;i++) {
            if(busy[i] || narrow(i) || !slots[i].ready() || stock[i].sheet!=sheet || !(stock[i].pieces&pieces) || std::find(out.begin(),out.end(),i)!=out.end() || theirs.has(stock[i].item)) continue;
            bool worn=now_.has(stock[i].item);
            if(worn && !isOurs(stock[i].item)) continue;      // a tattoo the player has
            worn|=onHer(stock[i].item);
            auto bits=[](U x){return int(x&1)+int(x>>1&1)+int(x>>2&1);};
            const int c=(3-bits(stock[i].pieces&pieces))*1000+worn*400+!whole(i)*600+slots[i].sold*200+bits(stock[i].pieces&~pieces)*50+i;
            if(c<cost) {cost=c;best=i;}
        }
        if(best<0) return {};
        out.push_back(best);pieces&=~stock[best].pieces;
    }
    return out;
}
// The list is also the order: a later one lies over an earlier one. What is put on last comes last in the look and, so it seems, is drawn last.
bool cross(const Put& a,const Put& b) { // could one cover the other
    U p=0,q=0;for(int i:a.slots) p|=stock[i].pieces;for(int i:b.slots) q|=stock[i].pieces;
    if(!(p&q)) return false;
    if(a.t.view!=b.t.view) return true;
    auto half=[](const Worn& t,bool y){const float c=std::fabs(std::cos(t.turn)),s=std::fabs(std::sin(t.turn));return (y?t.w*s+t.h*c:t.w*c+t.h*s)/2;};
    return std::fabs(a.t.x-b.t.x)<half(a.t,false)+half(b.t,false) && std::fabs(a.t.y-b.t.y)<half(a.t,true)+half(b.t,true);
}
std::vector<int> restack(const U* part,size_t n,const std::vector<int>& anew) { // the slots to put on (again), in that order: the new ones and those that would lie under what they should cover
    std::vector<int> out;std::vector<char> again_(on.size());std::vector<size_t> low(on.size(),~size_t(0)),high(on.size());
    for(size_t w=0;w<on.size();w++) {
        for(int i:on[w].slots) {
            const size_t at_=size_t(std::find(part,part+n,stock[i].item)-part);low[w]=std::min(low[w],at_);high[w]=std::max(high[w],at_);
            again_[w]|=std::find(anew.begin(),anew.end(),i)!=anew.end();
        }
        for(size_t v=0;v<w && !again_[w];v++) again_[w]=cross(on[v],on[w]) && (again_[v] || high[v]>low[w]);
        if(again_[w]) out.insert(out.end(),on[w].slots.begin(),on[w].slots.end());
    }
    return out;
}
// Makes the look agree with `want` in one rebuild (two if there is no other slot left for a changed one). False: no look now.
bool apply(Q now) {
    LARGE_INTEGER t0,t1,t2,t3,t4,hz;QueryPerformanceCounter(&t0);
    if(!readLook(now_)) return false;
    readLook(theirs,1-me);                                    // a place both would have shows one picture on both
    const U handle=now_.handle;
    calm=false;endDress();
    {Pair ped;body_.clear();if(her(ped)) if(U set=readHer(ped)) ask(freeSet,{set});}
    std::vector<Put> next;std::vector<char> busy(slotCount),kept(on.size());
    for(int i=0;i<slotCount;i++) busy[i]=inUse(i,rest.on);
    shortage="";
    std::vector<int> spot(want.size(),-1);
    for(size_t w=0;w<want.size();w++) for(size_t i=0;i<on.size() && spot[w]<0;i++) {
        if(kept[i] || !(on[i].t==want[w])) continue;
        bool all=true;for(int s:on[i].slots) all&=now_.has(stock[s].item);
        if(all) {kept[i]=1;spot[w]=int(i);for(int s:on[i].slots) busy[s]=1;}
    }
    for(size_t i=0;i<on.size();i++) if(!kept[i]) for(int s:on[i].slots) giveBack(s);
    std::vector<int> fresh_;
    U few=0;                                                  // sheets short of places: no part past a leg's cut may cost another tattoo its place
    {auto full=busy;for(size_t w=0;w<want.size();w++) if(spot[w]<0 && !want[w].off) for(const Fit& f:fit(views[size_t(want[w].view)],want[w])) {const auto s=take(f.sheet,f.pieces,full);if(s.empty() && !f.more) few|=1u<<f.sheet;for(int i:s) full[size_t(i)]=1;}}
    for(size_t w=0;w<want.size();w++) {
        if(spot[w]>=0) {next.push_back(on[size_t(spot[w])]);continue;}
        Put p{want[w],{}};
        if(want[w].off) {next.push_back(std::move(p));continue;}
        for(const Fit& f:fit(views[size_t(want[w].view)],want[w])) {
            if(f.more && few>>f.sheet&1) {shortage=tr("Не хватило места для всей картинки: сними одну из тату","No room for the whole picture: take one of the tattoos off");continue;}
            auto s=take(f.sheet,f.pieces,busy);
            if(s.empty()) {shortage=tr("Не хватило места для всей картинки: сними одну из тату","No room for the whole picture: take one of the tattoos off");continue;}
            for(int i:s) {if(write(i,picOf(want[w]),f.m,own1(),&f,want[w].fade)) {busy[i]=1;p.slots.push_back(i);fresh_.push_back(i);} else giveBack(i);}
        }
        if(p.slots.empty()) {if(!*shortage) shortage=tr("Здесь нет кожи: подвинь тату на тело","No skin here: move the tattoo onto the body");}
        next.push_back(std::move(p));
    }
    QueryPerformanceCounter(&t1);
    bool changed=false,twice=false;
    for(int i:fresh_) {
        const U u=stock[i].item;
        if(!isOurs(u)) ours.push_back(u);
        if(std::find(once.begin(),once.end(),u)==once.end()) once.push_back(u);
        twice|=onHer(u);painted[size_t(i)]=onHer(u);
    }
    for(U u:ours) { // whatever is ours, worn and no longer kept goes
        bool stay=false;for(int i=0;i<slotCount;i++) stay|=stock[i].item==u && busy[i] && std::find(fresh_.begin(),fresh_.end(),i)==fresh_.end();
        if(stay || !now_.has(u)) continue;
        if(!wear(handle,u,false)) note("a borrowed tattoo could not be taken off",VISE_LOG_WARN);
        changed=true;for(int i:fresh_) twice|=stock[i].item==u;
    }
    on=std::move(next);
    std::vector<int> stack=fresh_;                            // taking one off may move the others: look again until nothing is left to do
    while(readLook(now_)) {
        const auto rest_=restack(now_.part,now_.n,stack);const bool done=rest_.size()==stack.size();
        for(int i:rest_) if(std::find(stack.begin(),stack.end(),i)==stack.end()) changed|=wear(handle,stock[i].item,false);
        stack=rest_;if(done) break;
    }
    if(twice) {later=stack;again=now+200;}                    // off now and on a moment later: surely drawn anew
    else for(int i:stack) if(!wear(handle,stock[i].item,true)) note("a borrowed tattoo could not be put on",VISE_LOG_WARN);
    QueryPerformanceCounter(&t2);
    if(changed || !fresh_.empty()) show();
    QueryPerformanceCounter(&t3);keep();QueryPerformanceCounter(&t4);QueryPerformanceFrequency(&hz);
    if(changed || !fresh_.empty()) {
        const auto ms=[&](LARGE_INTEGER a,LARGE_INTEGER b){return int((b.QuadPart-a.QuadPart)*1000/hz.QuadPart);};
        char t[200];sprintf_s(t,"%zu tattoos on %s, %zu new places, %s; ms: places %d, items %d, shown %d, file %d",on.size(),names_[me],fresh_.size(),*shortage?"some did not fit":twice?"two rebuilds":"one rebuild",ms(t0,t1),ms(t1,t2),ms(t2,t3),ms(t3,t4));note(t);
    }
    watchHer(now);
    return true;
}
// Until she wears what the look has of ours, and nothing else that was ours. Only for a while after a change: a salon may be trying things on her later.
void dress(Q now) {
    if(now<dressFrom || now>=dressTill) {if(dressSet && now>=dressTill) endDress();return;}
    Pair p;
    if(dressSet) {
        if(her(p) && yes(hasLoaded,{dressAsk.lo,dressAsk.hi})) {
            if(!yes(putOn,{p.lo,p.hi,dressAsk.lo,dressAsk.hi,0})) note(me?"Jason could not be dressed anew":"Lucia could not be dressed anew",VISE_LOG_WARN);
        } else if(now<dressEnd) return;
        endDress();dressFrom=now+1000;return;
    }
    dressFrom=now+300;
    static Look l;
    if(!readLook(l) || !her(p)) return;
    const U set=readHer(p);
    if(!set) return;
    int wrong=0;
    for(U u:once) if(onHer(u) && !l.has(u)) wrong+=yes(nRemove,{set,u});
    bool bare=false;                                          // first without these, the next time with them
    for(auto& o:on) for(int i:o.slots) if(const U u=stock[i].item;!onHer(u)) {painted[size_t(i)]=0;if(l.has(u)) wrong+=yes(nInsert,{set,Q(fresh)<<32|u});}
        else if(painted[size_t(i)] && l.has(u)) {bare=true;wrong+=yes(nRemove,{set,u});}
    const auto stack=bare?std::vector<int>{}:restack(body_.data(),body_.size(),{});    // on her in another order than the list has
    if(!stack.empty() && dressed<2) {
        for(int i:stack) yes(nRemove,{set,stock[i].item});
        for(int i:stack) if(l.has(stock[i].item)) wrong+=yes(nInsert,{set,Q(fresh)<<32|stock[i].item});
    }
    if(!wrong) {ask(freeSet,{set});if(!stack.empty()) {dressTill=0;note("the game keeps its own order of the tattoos",VISE_LOG_WARN);}return;}
    if(++dressed>4) {ask(freeSet,{set});dressTill=0;note(me?"Jason keeps other tattoos on than his look has":"Lucia keeps other tattoos on than her look has",VISE_LOG_WARN);return;}
    if(yes(loadSet,{set})) {dressAsk=ask(askFor,{set});dressAsk.hi=U(dressAsk.hi);}
    if(!(dressAsk.lo|dressAsk.hi)) {ask(freeSet,{set});return;}
    dressSet=set;dressEnd=now+3500;
    char t[120];sprintf_s(t,"the game left %d tattoos on %s as they were: dressed anew",wrong,names_[me]);note(t);
}
bool stillOn() { // of those to come back with another picture: she has to lose the old one first
    if(dressSet) return true;
    Pair p;U set;
    if(!her(p) || !(set=readHer(p))) return false;
    ask(freeSet,{set});
    bool still=false;for(int i:later) {if(onHer(stock[i].item)) still=true;else painted[size_t(i)]=0;}
    return still;
}
void finish(Q now) { // the second half of a change that needs two rebuilds
    again=0;
    if(!readLook(now_)) return;
    for(int i:later) if(!now_.has(stock[i].item)) wear(now_.handle,stock[i].item,true);
    later.clear();show();watchHer(now);
}
bool agrees(const Look& l) {
    for(auto& p:on) for(int s:p.slots) if(!l.has(stock[s].item)) return false;
    for(U u:ours) if(l.has(u)) {bool used=false;for(int i=0;i<slotCount;i++) used|=stock[i].item==u && inUse(i);if(!used) return false;}
    return true;
}

struct Cam { float ang=0,tilt=0,zoom=1,at[3]={0,-.15f,0}; };  // looks at a point of the body; zoom 1: all of her
struct Dot { int t; float b,c,z; };                           // triangle and the place in it
struct Raster { int w=0,h=0; std::vector<Dot> d; };
struct Eye { float ca,sa,ct,st,s,w,h; const float* at_;
    Eye(const Cam& c,int W,int H):ca(std::cos(c.ang)),sa(std::sin(c.ang)),ct(std::cos(c.tilt)),st(std::sin(c.tilt)),s(c.zoom*float(H)/1.86f),w(float(W)/2),h(float(H)/2),at_(c.at) {}
    void turn(const float* v,float* o) const {const float z=ca*v[2]-sa*v[0];o[0]=ca*v[0]+sa*v[2];o[1]=ct*v[1]-st*z;o[2]=st*v[1]+ct*z;}
    void point(const float* v,float* o) const {const float q[3]={v[0]-at_[0],v[1]-at_[1],v[2]-at_[2]};turn(q,o);o[0]=o[0]*s+w;o[1]=h-o[1]*s;}
};
constexpr float capAway=10;                                  // the shoulder's dots are kept this far aside of the arms', only a part for the shoulder finds them
// No arms' sheet on the trunk but for the shoulder. mark: Vert::cloth; -1 arm, -2 trunk on a figure with a picture of its own, which is not laid out like the game's skin.
void armsOnly(float uv[3][2],int kind,const float* at_,float mark) {
    if(kind!=2 || (mark<0?mark>-1.5f:at_[1]*1.125f<=armEnd)) return;
    if(uv[2][1]>=capTop && uv[2][1]<capEnd && uv[2][0]>-3) uv[2][0]+=capAway;else uv[2][0]=uv[2][1]=-20;
} // the torso has 1024 of the 1152 lines of the figure's picture
void raster(const Cam& c,int W,int H,Raster& r) {
    r.w=W;r.h=H;r.d.assign(size_t(W)*size_t(H),{-1,0,0,-1e9f});
    const Eye e(c,W,H);std::vector<float> q(body->v.size()*3);
    for(size_t i=0;i<body->v.size();i++) e.point(body->v[i].p,&q[i*3]);
    for(size_t t=0;t+2<body->t.size();t+=3) {
        const float *a=&q[body->t[t]*3],*b=&q[body->t[t+1]*3],*d=&q[body->t[t+2]*3];
        const float ux=b[0]-a[0],uy=b[1]-a[1],vx=d[0]-a[0],vy=d[1]-a[1],k=ux*vy-vx*uy;
        if(k>=-1e-6f) continue;                               // turned away
        const int x0=std::max(0,int(std::ceil(std::min({a[0],b[0],d[0]})-.5f))),x1=std::min(W-1,int(std::floor(std::max({a[0],b[0],d[0]})-.5f))),
                  y0=std::max(0,int(std::ceil(std::min({a[1],b[1],d[1]})-.5f))),y1=std::min(H-1,int(std::floor(std::max({a[1],b[1],d[1]})-.5f)));
        for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) {
            const float px=float(x)+.5f-a[0],py=float(y)+.5f-a[1],m=(px*vy-vx*py)/k,n=(ux*py-px*uy)/k;
            if(m<-1e-4f || n<-1e-4f || m+n>1.0001f) continue;
            const float z=a[2]+m*(b[2]-a[2])+n*(d[2]-a[2]);Dot& o=r.d[size_t(y)*size_t(W)+size_t(x)];
            if(z>o.z) o={int(t),m,n,z};
        }
    }
}
template<class G> void mix(const Dot& d,G get,float* o,int n) { // a value of the three corners at the dot
    const float *a=get(body->v[body->t[size_t(d.t)]]),*b=get(body->v[body->t[size_t(d.t)+1]]),*c=get(body->v[body->t[size_t(d.t)+2]]);
    for(int i=0;i<n;i++) o[i]=a[i]+d.b*(b[i]-a[i])+d.c*(c[i]-a[i]);
}
void colour(const float* at_,int level,float* o) { // of the picture, smooth between its dots
    const int l=std::clamp(level,0,levels-1),W=body->w>>l,H=body->h>>l;
    const float x=std::clamp(at_[0]*float(W)-.5f,0.f,float(W)-1.01f),y=std::clamp(at_[1]*float(H)-.5f,0.f,float(H)-1.01f);const int i=int(x),j=int(y);const float fx=x-float(i),fy=y-float(j);
    const uint8_t *a=&body->pic[l][size_t(j*W+i)*3],*b=a+W*3;
    for(int k=0;k<3;k++) o[k]=(float(a[k])*(1-fx)+float(a[k+3])*fx)*(1-fy)+(float(b[k])*(1-fx)+float(b[k+3])*fx)*fy;
}
struct Ink { const Picture* p; std::vector<Fit> f; bool sel; float dots; bool grey; float op; }; // dots: about how many of the screen across it
void sample(const std::vector<uint8_t>& from_,int n,float a,float b,float* c) { // smooth between the preview's dots
    const float x=std::clamp(a*float(n)-.5f,0.f,float(n)-1.01f),y=std::clamp(b*float(n)-.5f,0.f,float(n)-1.01f);const int i=int(x),j=int(y);const float fx=x-float(i),fy=y-float(j);
    const uint8_t* q=&from_[size_t(j*n+i)*4];c[0]=c[1]=c[2]=c[3]=0;
    const float k[4]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy};const uint8_t* s[4]={q,q+4,q+n*4,q+n*4+4};
    for(int m=0;m<4;m++) {const float w=k[m]*float(s[m][3]);for(int o=0;o<3;o++) c[o]+=w*float(s[m][o]);c[3]+=w;}
    if(c[3]>0) for(int o=0;o<3;o++) c[o]/=c[3];
    c[3]/=255;
}
bool on_(const Fit& f,const float uv[3][2],int kind,float& a,float& b) { // the dot's place in a tattoo, the way the game puts it on the skin
    if(kind<1 || kind>3 || !(f.pieces>>(kind-1)&1)) return false;
    const float u=uv[f.sheet-2][0]-(f.cap?capAway:0),v=uv[f.sheet-2][1];if(u<-3 || u<f.lo || u>=f.hi || v<f.up || v>=f.down) return false;
    a=u*f.m[0]+v*f.m[2]+f.m[4];b=u*f.m[1]+v*f.m[3]+f.m[5];return a>=0 && a<1 && b>=0 && b<1;
}
void shade(const Raster& r,const Cam& c,const std::vector<Ink>& inks,std::vector<uint8_t>& out) {
    const Eye e(c,r.w,r.h);const float near_=std::log2(e.s);out.assign(r.d.size()*4,0);
    for(size_t i=0;i<r.d.size();i++) {
        const Dot& d=r.d[i];if(d.t<0) continue;
        const Vert& one=body->v[body->t[size_t(d.t)]];const int kind=int(one.kind);float p[2],n0[3],n[3],uv[3][2],k[3];
        mix(d,[](const Vert& v){return v.at;},p,2);mix(d,[](const Vert& v){return v.n;},n0,3);e.turn(n0,n);
        const float len=1/std::max(1e-6f,std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]));for(float& v:n) v*=len;
        colour(p,int(body->dense[size_t(d.t)/3]-near_+.5f),k);
        if(kind<4 && !inks.empty()) {
            mix(d,[](const Vert& v){return &v.uv[0][0];},&uv[0][0],6);armsOnly(uv,kind,p,one.cloth);
            for(const Ink& t:inks) for(const Fit& f:t.f) {
                float a,b,q[4];if(!on_(f,uv,kind,a,b)) continue;
                if(t.dots>200) sample(t.p->small,side,a,b,q);else sample(t.p->tiny,small,a,b,q);
                if(t.grey) {constexpr float ink[3]={34,46,58};q[3]*=std::sqrt(1-(q[0]+q[1]+q[2])/765);for(int o=0;o<3;o++) q[o]=ink[o];} // as add.py makes the copy
                q[3]*=t.op;
                for(int o=0;o<3;o++) k[o]+=(q[o]-k[o])*q[3];
                if(t.sel) {const float rim=std::min({a,1-a,b,1-b})*t.dots;if(rim<2.5f) for(float& v:k) v+=(255-v)*.75f;}
            }
        }
        const float light=std::max(0.f,-.4f*n[0]+.5f*n[1]+.77f*n[2]),edge=std::pow(1-std::clamp(n[2],0.f,1.f),3.f)*34;
        const float s[3]={.44f+.62f*light,.40f+.64f*light,.39f+.65f*light},cool[3]={.7f,.8f,1.f};
        uint8_t* o=&out[i*4];for(int j=0;j<3;j++) o[j]=uint8_t(std::clamp(k[j]*s[j]+edge*cool[j],0.f,255.f));o[3]=255;
    }
}
// The place on the drawing views of a dot of the figure; `keep` is the view to stay on while both show it.
bool toView(const float uv[3][2],int kind,int keep,int& view,float& x,float& y) {
    float best=.03f;int cell_=-1;
    for(int i=0;i<int(views.size());i++) for(int c=0;c<int(views[size_t(i)].cells.size());c++) {
        const Cell& k=views[size_t(i)].cells[size_t(c)];if(!k.piece || k.piece!=kind) continue;
        const float d=std::fabs(k.u-uv[k.sheet-2][0])+std::fabs(k.v-uv[k.sheet-2][1])+(i==keep?0:.008f);
        if(d<best) {best=d;cell_=c;view=i;}
    }
    if(cell_<0) return false;
    const View& v=views[size_t(view)];const Cell& k=v.cells[size_t(cell_)];const int cx=cell_%v.gw,cy=cell_/v.gw;
    auto same=[&](int o)->const Cell*{const Cell& n=v.cells[size_t(o)];return n.piece && n.sheet==k.sheet && std::fabs(n.u-k.u)<.05f && std::fabs(n.v-k.v)<.05f?&n:nullptr;};
    float fx=0,fy=0;const int sx=cx+1<v.gw && same(cell_+1)?1:-1,sy=cy+1<v.gh && same(cell_+v.gw)?1:-1; // between the cells
    const Cell *a=cx+sx>=0?same(cell_+sx):nullptr,*b=cy+sy>=0?same(cell_+sy*v.gw):nullptr;
    if(a && b) {
        const float au=(a->u-k.u)*float(sx),av=(a->v-k.v)*float(sx),bu=(b->u-k.u)*float(sy),bv=(b->v-k.v)*float(sy),du=uv[k.sheet-2][0]-k.u,dv=uv[k.sheet-2][1]-k.v,q=au*bv-av*bu;
        if(std::fabs(q)>1e-10f) {fx=std::clamp((du*bv-dv*bu)/q,-1.f,1.f);fy=std::clamp((au*dv-av*du)/q,-1.f,1.f);}
    }
    x=(float(cx)+.5f+fx)/float(v.gw);y=(float(cy)+.5f+fy)/float(v.gw);return true;
}

// --- the editor: hook thread, painter thread and overlay thread only touch this, under its lock ---
struct Rect { float x,y,w,h; bool has(float a,float b) const {return a>=x && b>=y && a<x+w && b<y+h;} };
constexpr int perPage=7;
enum Button { NONE=-1, GO_LEFT, GO_UP, GO_RIGHT, GO_DOWN, SMALLER, BIGGER, LEFT_, RIGHT_, GREY, TAKE_OFF, SPIN, FLY, LAYERS, LIVE, LANG, UNDO, SAVE, BACK, NEXT, HER, HIM, PICTURES, FOLDER, PLAY, BUTTONS }; // the first four in the order of the arrow keys; from HER on: only without the game
const char* const caption[2][BUTTONS]={{"","","","","Меньше","Больше","Наклон <","Наклон >","Ч/Б","Убрать","Крутить","Полёт F","Слои","Камера","EN","Шаг назад","Готово","<",">","Люсия","Джейсон","Добавить картинки","Папка","Играть"},
                                      {"","","","","Smaller","Bigger","Tilt <","Tilt >","B&W","Take off","Spin","Fly F","Layers","Camera","RU","Step back","Done","<",">","Lucia","Jason","Add pictures","Folder","Play"}};
struct Spot { const char *name,*en; Cam c; };
const Spot tabs[]={{"Всё тело","Whole body",{}},{"Спина","Back",{3.1416f,0,2.1f,{0,.2f,0}}},{"Грудь","Chest",{0,0,2.4f,{0,.27f,0}}},{"Правая рука","Right arm",{3.1416f,1.1f,2.2f,{-.46f,.36f,0}}},{"Левая рука","Left arm",{3.1416f,1.1f,2.2f,{.46f,.36f,0}}},{"Ноги","Legs",{0,0,1.7f,{0,-.5f,0}}},{"Лицо","Face",{0,0,5,{0,.67f,0}}}};
constexpr int faceTab=6;
struct Editor {
    std::mutex lock;
    std::vector<Worn> list;
    std::vector<std::vector<Fit>> fits;                       // of the list, for drawing and for the mouse
    std::vector<Worn> fitted;
    Cam cam,goal;
    int sel=-1,top=0,tab=0;                                   // top: first picture in the row
    float W=1920,H=1080,x=600,y=500;                          // the screen and the own cursor
    bool drag=false,pulled=false,moved=false,turn=false,pan=false,hold=false,slide=false,spin=true,shift=false,ctrl=false,fly=false,free=false,look=false,layers=true; // free: the game's camera flies by itself; look: the mouse turns it while held, fly: all the time
    float lookX=0,lookY=0,lens=1;                             // of the free camera: how far the mouse went, the wheel
    float dx=0,dy=0,went=0;                                   // went: how far the mouse moved with the right button down
    bool down[256]{},ate[256]{};                              // ate: this press was kept from the game
    Q wheelAt=0,opened=0;
    int layerTop=0;                                           // the first layer seen in the list
    bool dirty=true,thumbs=true;
    const char* hint="";
} ed;
std::atomic<bool> placed{};                                  // the menu was moved: to be remembered
int edited=0;                                                 // whose tattoos the editor shows
std::atomic<bool> open_{},applyAsked{},saveAsked{},hooksOn{},menuUp{},camera{};
std::atomic<int> undoAsked{},appAsked{NONE};
std::atomic<Q> drawnAt{};
std::vector<std::vector<int>> rows_() { // the list of layers, the topmost first: all pieces of one tattoo are one row, its topmost piece first
    std::vector<std::vector<int>> o;std::vector<const Picture*> p;for(auto& t:ed.list) p.push_back(find(t.key));
    for(int i=int(ed.list.size())-1;i>=0;i--) {
        const Picture* q=p[size_t(i)];const auto r=!q || q->whole.empty()?o.end():std::find_if(o.begin(),o.end(),[&](auto& l){const Picture* c=p[size_t(l[0])];return c && c->whole==q->whole;});
        if(r==o.end()) o.push_back({i});else r->push_back(i);
    }
    return o;
}
struct Layout { float s; int top; Rect fade,panel,grip,tabs,stage,row,cell,layers,button[BUTTONS];
    Rect layer(int n) const {return {layers.x+8*s,layers.y+(52+44*float(n-top))*s,layers.w-16*s,42*s};} // the n-th from the top
    Rect mark(int n,int part) const {const Rect r=layer(n);return {r.x+r.w+float(part*32-164)*s,r.y+4*s,32*s,34*s};} // 1 eye, 2 up, 3 down, 4 bin
};
Layout layout() {
    Layout l{};const float s=l.s=offline?std::min(ed.H/1000,ed.W/1320):std::min(ed.H/1080,ed.W/1500);
    l.panel={std::clamp((40+panelX)*s,-552*s,ed.W-368*s),std::clamp((ed.H-1000*s)/2+panelY*s,-600*s,ed.H-760*s),920*s,1000*s};const Rect& p=l.panel; // the strip to drag it by stays on the screen
    if(offline) l.panel={(ed.W-1320*s)/2,(ed.H-1000*s)/2,920*s,1000*s};
    l.grip={p.x,p.y+640*s,p.w,112*s};
    l.stage={p.x,p.y,p.w,640*s};
    l.row={p.x+47*s,p.y+756*s,826*s,112*s};l.cell={l.row.x,l.row.y,l.row.w/perPage,l.row.h};
    l.tabs={p.x+20*s,p.y+894*s,p.w-40*s,42*s};
    auto b=[&](int i,float x,float y,float w,float h=38){l.button[i]={p.x+x*s,p.y+y*s,w*s,h*s};};
    b(SPIN,776,20,120);b(FLY,776,64,120);b(LAYERS,776,108,120);b(LIVE,776,152,120);b(LANG,24,20,64);if(offline) l.button[LAYERS]=l.button[FLY];
    const float w=370*s,right=p.x+p.w+10*s,all=float(rows_().size()),h=(60+44*std::clamp(all,1.f,float(rowsMost)))*s;l.top=std::clamp(ed.layerTop,0,std::max(0,int(all)-rowsMost)); // beside the menu, where there is room
    l.layers={std::clamp(right+w<=ed.W?right:p.x-10*s-w,0.f,std::max(0.f,ed.W-w)),std::clamp(p.y,0.f,std::max(0.f,ed.H-h)),w,h};
    float x=24;for(int i=SMALLER;i<=TAKE_OFF;i++) {b(i,x,592,112);x+=114;}
    b(GO_LEFT,776,544,38);b(GO_UP,817,502,38);b(GO_DOWN,817,544,38);b(GO_RIGHT,858,544,38);
    l.fade={p.x+720*s,p.y+588*s,176*s,46*s};
    b(UNDO,630,948,138);b(SAVE,772,948,124);b(BACK,8,756,34,112);b(NEXT,878,756,34,112);
    if(offline) {b(HER,936,62,184,46);b(HIM,1124,62,184,46);b(PICTURES,936,116,372,46);b(FOLDER,936,170,184,46);b(PLAY,1124,170,184,46);l.layers={p.x+937*s,p.y+228*s,w,h};}
    return l;
}
bool shown(int b) {if(b>=HER) return offline;if((b==LIVE || b==FLY) && offline) return false;return b>TAKE_OFF?(b<BACK || int(shelf.size())>perPage):ed.sel>=0;}
bool onLayers(const Layout& l,float x,float y) {return ed.layers && l.layers.has(x,y);}
bool onPerson(const Layout& l,float x,float y) {return !offline && !l.panel.has(x,y) && !onLayers(l,x,y);}
int buttonAt(const Layout& l,float x,float y) {for(int i=0;i<BUTTONS;i++) if(shown(i) && l.button[i].has(x,y)) return i;return NONE;}
void refit() {
    if(ed.fitted==ed.list) return;
    std::vector<std::vector<Fit>> f;
    for(const Worn& t:ed.list) {const auto o=std::find(ed.fitted.begin(),ed.fitted.end(),t);f.push_back(o==ed.fitted.end()?fit(views[size_t(t.view)],t):ed.fits[size_t(o-ed.fitted.begin())]);}
    ed.fits=std::move(f);ed.fitted=ed.list;
}
struct Hit { int kind; float uv[3][2],p[3]; };
bool hitAt(const Layout& l,float x,float y,Hit& o) { // what of the body is under a point of the screen
    if(!l.stage.has(x,y)) return false;
    const Eye e(ed.cam,int(l.stage.w),int(l.stage.h));const float px=x-l.stage.x,py=y-l.stage.y;Dot d{-1,0,0,-1e9f};
    std::vector<float> q(body->v.size()*3);for(size_t i=0;i<body->v.size();i++) e.point(body->v[i].p,&q[i*3]);
    for(size_t t=0;t+2<body->t.size();t+=3) {
        if(body->v[body->t[t]].kind>4) continue;                // through the hair
        const float *a=&q[body->t[t]*3],*b=&q[body->t[t+1]*3],*c=&q[body->t[t+2]*3];
        const float ux=b[0]-a[0],uy=b[1]-a[1],vx=c[0]-a[0],vy=c[1]-a[1],k=ux*vy-vx*uy;if(k>=-1e-6f) continue;
        const float m=((px-a[0])*vy-vx*(py-a[1]))/k,n=(ux*(py-a[1])-(px-a[0])*uy)/k,z=a[2]+m*(b[2]-a[2])+n*(c[2]-a[2]);
        if(m>=-1e-4f && n>=-1e-4f && m+n<=1.0001f && z>d.z) d={int(t),m,n,z};
    }
    if(d.t<0) return false;
    o.kind=int(body->v[body->t[size_t(d.t)]].kind);mix(d,[](const Vert& v){return &v.uv[0][0];},&o.uv[0][0],6);float p[2];mix(d,[](const Vert& v){return v.at;},p,2);armsOnly(o.uv,o.kind,p,body->v[body->t[size_t(d.t)]].cloth);mix(d,[](const Vert& v){return v.p;},o.p,3);return true;
}
int under(const Hit& h) { // the topmost tattoo there
    refit();float a,b;
    for(int i=int(ed.list.size())-1;i>=0;i--) if(!ed.list[size_t(i)].off) for(const Fit& f:ed.fits[size_t(i)]) if(on_(f,h.uv,h.kind,a,b)) return i;
    return -1;
}
const Vert* skinAt(const Cell& k) { // the point of the figure nearest to a place on the drawing views
    const Vert* at_=nullptr;float near_=1e9f;
    for(const Vert& q:body->v) if(int(q.kind)==k.piece && !(q.cloth>0) && (k.sheet!=4 || k.piece!=2 || (q.p[0]>0)==(k.tile==1))) { // the arms meet on their sheet
        const float d=std::hypot(q.uv[k.sheet-2][0]-k.u,q.uv[k.sheet-2][1]-k.v);if(d<near_) {near_=d;at_=&q;}}
    return at_;
}
const Cell* middle(const Worn& t) { // the skin nearest to the middle of a tattoo
    const View& v=views[size_t(t.view)];int best=-1;float near_=1e9f;
    for(int c=0;c<int(v.cells.size());c++) if(v.cells[size_t(c)].piece) {const float d=std::hypot((float(c%v.gw)+.5f)/float(v.gw)-t.x,(float(c/v.gw)+.5f)/float(v.gw)-t.y);if(d<near_) {near_=d;best=c;}}
    return best<0?nullptr:&v.cells[size_t(best)];
}
void face(const Worn& t) { // turns the figure so that the tattoo is in front
    const Cell* const c=middle(t);if(!c) return;
    const Cell& k=*c;const Vert* const at_=skinAt(k);
    if(!at_) return;
    ed.spin=false;ed.goal.ang=std::atan2(-at_->n[0],at_->n[2]);ed.goal.tilt=std::clamp(std::asin(std::clamp(at_->n[1],-1.f,1.f)),-1.2f,1.2f);
    ed.goal.zoom=std::clamp(.75f/std::max(.1f,std::max(t.w,t.h)*body->wide[size_t(t.view)]),1.f,k.piece==1?5.f:3.f);
    for(int i=0;i<3;i++) ed.goal.at[i]=at_->p[i]*std::min(1.f,(ed.goal.zoom-.6f));
}
void drop(int i) {
    if(i<0 || i>=int(ed.list.size())) return;
    const Q k=ed.list[size_t(i)].key;ed.list.erase(ed.list.begin()+i);std::erase_if(ed.list,[&](const Worn& w){return together_(w.key,k);});ed.sel=-1;ed.drag=false;ed.dirty=true;applyAsked=true;
}
void toLimb(Worn& t) { // in the middle of that limb, no wider than it
    const View& v=views[size_t(t.view)];const int c=std::clamp(int(t.y*float(v.gw)),0,v.gh-1)*v.gw+std::clamp(int(t.x*float(v.gw)),0,v.gw-1);
    if(!v.cells[size_t(c)].piece) return;
    int a=c,b=c;
    while(a%v.gw && v.cells[size_t(a-1)].piece) a--;
    while((b+1)%v.gw && v.cells[size_t(b+1)].piece) b++;
    const float k=std::min(1.f,float(b-a+1)/float(v.gw)/t.w);t.x=(float(a%v.gw+b%v.gw)/2+.5f)/float(v.gw);t.w*=k;t.h*=k;
}
void add(const Picture& p) {
    if(ed.list.size()>=mostWorn) {ed.hint=tr("Больше тату не поместится","No more tattoos fit");return;}
    Worn t{p.key,p.view,p.x,p.y,p.w,p.h,0};
    const bool face_=ed.tab==faceTab;
    if(p.view<0 || face_) { // onto the skin that is in front now
        const Layout l=layout();const float X=l.stage.x+l.stage.w/2,Y=l.stage.y+l.stage.h/2;bool ok=false;ed.cam=ed.goal;
        for(int r=0;r<14 && !ok;r++) for(int a=0;a<(r?12:1) && !ok;a++) {
            Hit h;const float q=float(a)*.5236f,R=float(r)*24*l.s;
            ok=hitAt(l,X+R*std::cos(q),Y+R*std::sin(q),h) && toView(h.uv,h.kind,-1,t.view,t.x,t.y);
        }
        if(!ok) {t.view=0;t.x=.5f;t.y=.55f;}
        const float k=face_?std::min(1.f,.09f/std::max(t.w,t.h)/body->wide[size_t(t.view)]):body->wide[0]/body->wide[size_t(t.view)];t.w*=k;t.h*=k;toLimb(t); // on the face 9 cm to begin with
    }
    ed.list.push_back(t);ed.sel=int(ed.list.size())-1;ed.layerTop=0;ed.dirty=true;ed.hint="";applyAsked=true;face(t);
}
bool has(const Item& t,Q key) {return std::any_of(t.pics.begin(),t.pics.end(),[&](int i){return pictures[size_t(i)].key==key;});}
bool wears(const Item& t) {return std::all_of(t.pics.begin(),t.pics.end(),[&](int i){return std::any_of(ed.list.begin(),ed.list.end(),[&](const Worn& w){return w.key==pictures[size_t(i)].key;});});}
// Several pictures at once, each exactly where it was drawn; once more takes them off. A set for the whole body goes on instead of another one.
void addAll(const Item& t) {
    const bool off_=wears(t);auto l=ed.list;
    std::erase_if(l,[&](const Worn& w){return has(t,w.key) || (t.set && std::any_of(shelf.begin(),shelf.end(),[&](const Item& o){return o.set && has(o,w.key);}));});
    if(!off_) {
        if(l.size()+t.pics.size()>mostWorn) {ed.hint=tr("Больше тату не поместится","No more tattoos fit");return;}
        for(int i:t.pics) {const Picture& p=pictures[size_t(i)];l.push_back({p.key,p.view,p.x,p.y,p.w,p.h,0});}
    }
    ed.list=l;ed.sel=-1;ed.drag=false;ed.dirty=true;ed.hint="";applyAsked=true;
    if(t.set) {ed.tab=0;ed.goal={};ed.spin=true;} else if(!off_) face(l.back());
}
void size_(float k) {
    if(ed.sel<0) return;
    Worn& t=ed.list[size_t(ed.sel)];k=std::clamp(k,.03f/std::min(t.w,t.h),3/std::max(t.w,t.h));t.w*=k;t.h*=k;ed.dirty=true;
}
void dress(bool grey,int fade) { // of all pieces of the chosen one
    refit();const Worn t=ed.list[size_t(ed.sel)];
    for(size_t i=0;i<ed.list.size();i++) if(Worn& w=ed.list[i];int(i)==ed.sel || together_(w.key,t.key)) {w.grey=grey;w.fade=fade;ed.fitted[i]=w;} // its place is the same
    ed.dirty=true;
}
void slide_(const Layout& l) {dress(ed.list[size_t(ed.sel)].grey,int(std::lround(std::clamp((ed.x-l.fade.x-8*l.s)/(l.fade.w-16*l.s),0.f,1.f)*fadeMost/5))*5);}
void greyOut() {
    const Worn t=ed.list[size_t(ed.sel)];bool any=false,late=false;
    for(const Worn& w:ed.list) if(w==t || together_(w.key,t.key)) if(const Picture* p=find(w.key)) {any|=p->grey!=0;late|=p->fresh && !offline;}
    ed.hint=late?tr("Ч/Б новой картинки появится после перезапуска игры","Black and white of a new picture comes with the next start"):any?"":tr("Эта тату и так без цвета","This one has no colours");
    if(any || t.grey) {dress(!t.grey,t.fade);applyAsked=true;}
}
void nudge(int b,Q now) { // a little step the way the arrow shows on the screen: 2 mm, with Shift 1 cm
    if(ed.sel<0) return;
    Worn& t=ed.list[size_t(ed.sel)];const View& v=views[size_t(t.view)];const float n=float(v.gw),step=(ed.shift?.01f:.002f)/body->wide[size_t(t.view)];
    auto cellAt=[&](float x,float y)->const Cell*{const int i=int(std::floor(x*n)),j=int(std::floor(y*n));if(i<0 || j<0 || i>=v.gw || j>=v.gh) return nullptr;const Cell& c=v.cells[size_t(j*v.gw+i)];return c.piece?&c:nullptr;};
    const Eye e(ed.cam,1000,1000);constexpr int dx[4]={-1,0,1,0},dy[4]={0,-1,0,1};const Cell* const here=middle(t);int way=b;float most=0; // which way on the drawing is that? An arm lies across on the figure, and upright there
    if(here) {const int c0=int(here-v.cells.data());const float x0=(float(c0%v.gw)+.5f)/n,y0=(float(c0/v.gw)+.5f)/n;for(int axis=0;axis<2;axis++) {
        float p[2][3];bool ok=true;                           // the figure's skin on either side, on one at the least
        for(int side_:{0,1}) {
            const int w=axis+side_*2;const Cell* to_=nullptr;for(float far_=.05f;far_>.01f && !to_;far_-=.01f) {to_=cellAt(x0+float(dx[w])*far_,y0+float(dy[w])*far_);if(to_ && (to_->piece!=here->piece || to_->sheet!=here->sheet)) to_=nullptr;}
            const Vert* const a=skinAt(to_?*to_:*here);if(a) e.point(a->p,p[side_]);else ok=false;
        }
        const float X=ok?p[1][0]-p[0][0]:0,Y=ok?p[1][1]-p[0][1]:0,len=std::hypot(X,Y),d=len>0?(X*float(dx[b])+Y*float(dy[b]))/len:0;
        if(std::fabs(d)>most) {most=std::fabs(d);way=axis+(d>0?2:0);}
    }}
    Worn to_=t;to_.x+=float(dx[way])*step;to_.y+=float(dy[way])*step;ed.spin=false;ed.hint="";
    if(fit(v,to_).empty()) {ed.hint=tr("Дальше перетащи мышкой","Drag it by mouse from here");return;}
    t=to_;ed.dirty=true;ed.wheelAt=now;
}
void turn_(float a) {if(ed.sel>=0) {Worn& t=ed.list[size_t(ed.sel)];t.turn=std::remainder(t.turn+a,6.2831853f);ed.dirty=true;}}
void page_(int by) {
    const int most=std::max(0,(int(shelf.size())-1)/perPage*perPage),was=ed.top;ed.top=std::clamp(ed.top+by,0,most);ed.thumbs|=ed.top!=was;
}
void glide(float x,float y,float most) { // the body goes by so many metres across the screen
    const Cam& c=ed.goal;const float ca=std::cos(c.ang),sa=std::sin(c.ang),ct=std::cos(c.tilt),st=std::sin(c.tilt);
    const float by[3]={y*st*sa-x*ca,y*ct,-y*st*ca-x*sa},low[3]={-most,-most-.3f,-most},high[3]={most,most,most};
    for(int i=0;i<3;i++) ed.goal.at[i]=std::clamp(ed.goal.at[i]+by[i],low[i],high[i]);
}
// The free camera: the game's own flies round (flyStep) while the menu stays. W S A D Q E at any time; the mouse looks while held beside the menu, or all the time after F.
void flight(bool on_) {
    ed.fly=on_ && !offline;ed.free|=ed.fly;ed.goal=ed.cam;ed.spin=ed.turn=ed.pan=ed.drag=ed.pulled=ed.look=false;
}
void together() {if(beside) ed.free=false;}                   // the menu's own turning and zooming takes the game's camera along again
void layerClick(const Layout& l) { // the list beside the menu, the topmost tattoo first
    auto rows=rows_();const int all=int(rows.size()),n=l.top+int((ed.y-l.layer(l.top).y)/(44*l.s));
    if(ed.y<l.layer(l.top).y || n<0 || n>=all || n>=l.top+rowsMost) return;
    const std::vector<int> row=rows[size_t(n)];const int i=row.back();const Worn now=ed.list[size_t(i)];
    int part=0;for(int p=1;p<5;p++) if(l.mark(n,p).has(ed.x,ed.y)) part=p;
    if(!part) {ed.sel=i;ed.dirty=true;if(row.size()>1) {ed.tab=0;ed.goal={};} else if(!now.off) face(now);return;}
    const Worn chosen=ed.sel>=0?ed.list[size_t(ed.sel)]:Worn{};const bool had=ed.sel>=0;
    if(part==4) drop(i);
    else if(part==1) for(int k:row) ed.list[size_t(k)].off=!now.off;
    else {
        const int to_=part==2?n-1:n+1;if(to_<0 || to_>=all) return;
        std::swap(rows[size_t(n)],rows[size_t(to_)]);std::vector<Worn> l2;
        for(size_t r=rows.size();r--;) for(size_t k=rows[r].size();k--;) l2.push_back(ed.list[size_t(rows[r][k])]);
        ed.list=l2;
    }
    if(had && part!=1) {const auto o=std::find(ed.list.begin(),ed.list.end(),chosen);ed.sel=o==ed.list.end()?-1:int(o-ed.list.begin());}
    ed.dirty=applyAsked=true;ed.hint="";
}
void follow();
void mouseMove(float dx,float dy) {
    std::lock_guard g(ed.lock);const float x0=ed.x,y0=ed.y;
    if(ed.fly || ed.look) {ed.free=true;ed.lookX+=dx*1080/ed.H;ed.lookY+=dy*1080/ed.H;return;}
    ed.x=std::clamp(ed.x+dx,0.f,ed.W-1);ed.y=std::clamp(ed.y+dy,0.f,ed.H-1);
    if(ed.slide) {slide_(layout());return;}
    if(ed.hold) {
        const Layout a=layout();panelX=(a.panel.x+ed.x-x0)/a.s-40;panelY=(a.panel.y+ed.y-y0-(ed.H-1000*a.s)/2)/a.s;
        const Layout b=layout();panelX=b.panel.x/b.s-40;panelY=(b.panel.y-(ed.H-1000*b.s)/2)/b.s;return;
    }
    if(ed.turn) {together();const float k=ed.H/1080*std::sqrt(ed.goal.zoom);ed.goal.ang+=dx*.009f/k;ed.goal.tilt=std::clamp(ed.goal.tilt+dy*.006f/k,-1.3f,1.3f);return;}
    if(ed.pan) { // the body goes along with the cursor
        if((ed.went+=std::hypot(dx,dy))<6) return;            // a click so far
        together();const float k=1.86f/(ed.goal.zoom*layout().stage.h);glide(dx*k,dy*k,.8f);return;
    }
    ed.pulled=ed.drag;                                         // the painter moves it, once a frame
}
std::atomic<bool> reword{};                                   // another language: the page of the F4 menu too
void mouseLeft(bool down,Q now=GetTickCount64()) {
    std::lock_guard g(ed.lock);
    if(ed.fly) {if(down) flight(false);return;}
    if(!down) {follow();if((ed.drag && ed.moved) || ed.slide) applyAsked=true;ed.slide=ed.drag=ed.moved=ed.turn=ed.look=false;if(ed.hold) {ed.hold=false;placed=true;}return;}
    const Layout l=layout();const int b=buttonAt(l,ed.x,ed.y);
    if(onLayers(l,ed.x,ed.y)) layerClick(l);
    else if(b!=NONE) {
        if(b<=GO_DOWN) nudge(b,now);
        else if(b==SMALLER || b==BIGGER) {size_(b==BIGGER?1.1f:1/1.1f);ed.wheelAt=now;}
        else if(b==LEFT_ || b==RIGHT_) {turn_(b==RIGHT_?.1745f:-.1745f);ed.wheelAt=now;}
        else if(b==GREY) greyOut();
        else if(b==TAKE_OFF) drop(ed.sel);
        else if(b==SPIN) ed.spin=!ed.spin;
        else if(b==FLY) flight(true);
        else if(b==LAYERS) ed.layers=!ed.layers;
        else if(b==LIVE) {if(ed.free) ed.free=false;else beside=!beside;placed=true;} // from a flight first back to where it was
        else if(b==LANG) {english=!english;arrange();ed.hint="";placed=reword=true;}
        else if(b==UNDO) undoAsked++;
        else if(b==SAVE) saveAsked=true;
        else if(b>=HER) appAsked=b;
        else page_(b==NEXT?perPage:-perPage);
    } else if(ed.sel>=0 && l.fade.has(ed.x,ed.y)) {ed.slide=true;ed.hint="";slide_(l);
    } else if(l.tabs.has(ed.x,ed.y)) {
        ed.tab=std::min(int(std::size(tabs))-1,int((ed.x-l.tabs.x)/l.tabs.w*float(std::size(tabs))));ed.goal=tabs[ed.tab].c;ed.spin=false;together();ed.sel=-1;ed.dirty=true;
    } else if(l.row.has(ed.x,ed.y)) {
        const size_t i=size_t(ed.top)+size_t((ed.x-l.row.x)/l.cell.w);
        if(i<shelf.size()) {if(shelf[i].set || shelf[i].pics.size()>1) addAll(shelf[i]);else add(pictures[size_t(shelf[i].pics[0])]);}
    } else if(l.stage.has(ed.x,ed.y) && !ed.pan) {
        Hit h;ed.spin=false;ed.goal=ed.cam;const int was=ed.sel;ed.sel=hitAt(l,ed.x,ed.y,h)?under(h):-1;ed.dirty|=ed.sel!=was;
        if(ed.sel<0) {ed.turn=true;return;}
        const Worn& t=ed.list[size_t(ed.sel)];int v=t.view;float x,y;ed.drag=true;ed.moved=false;ed.dx=ed.dy=0;
        if(toView(h.uv,h.kind,t.view,v,x,y) && v==t.view) {ed.dx=x-t.x;ed.dy=y-t.y;}
    } else if(onPerson(l,ed.x,ed.y)) {if(ed.free || !beside) ed.look=true;else {ed.spin=false;ed.goal=ed.cam;ed.turn=true;}}
    else if(!l.stage.has(ed.x,ed.y) && l.panel.has(ed.x,ed.y) && !offline) ed.hold=true; // anywhere without a button
}
void mouseRight(bool down) { // held and moved: the camera; a click: the tattoo there goes
    std::lock_guard g(ed.lock);Hit h;const Layout l=layout();
    if(ed.fly || (down && onLayers(l,ed.x,ed.y))) return;
    if(!down) ed.look=false;
    else if(!ed.drag && !ed.turn && onPerson(l,ed.x,ed.y) && !l.stage.has(ed.x,ed.y)) {ed.look=true;return;}
    if(down) {if(!ed.drag && !ed.turn && l.stage.has(ed.x,ed.y)) {ed.pan=true;ed.went=0;ed.spin=false;ed.goal=ed.cam;}return;}
    const bool click=ed.pan && ed.went<6;ed.pan=false;
    if(click && hitAt(l,ed.x,ed.y,h)) drop(under(h));
}
void mouseWheel(int d,Q now) {
    std::lock_guard g(ed.lock);const Layout l=layout();
    if(!d) return;
    if(ed.fly) {ed.lens*=std::pow(1.1f,-float(d)/120);return;}
    if(onLayers(l,ed.x,ed.y)) {ed.layerTop=l.top+(d<0?2:-2);return;} // layout() keeps it within the list
    if(l.row.has(ed.x,ed.y)) {page_(d<0?perPage:-perPage);return;}
    if(onPerson(l,ed.x,ed.y) && (ed.free || !beside)) {ed.free=true;ed.lens*=std::pow(1.1f,-float(d)/120);return;}
    Hit h;if(!l.stage.has(ed.x,ed.y) && !onPerson(l,ed.x,ed.y)) return;
    const bool skin=hitAt(l,ed.x,ed.y,h);const int i=skin?under(h):-1;
    if(i>=0) {
        ed.dirty|=ed.sel!=i;ed.sel=i;ed.wheelAt=now;
        if(ed.shift) turn_(float(d)/120*.0873f);else size_(std::pow(1.06f,float(d)/120));      // 5 degrees
        return;
    }
    together();const float was=ed.goal.zoom;ed.goal.zoom=std::clamp(was*std::pow(1.12f,float(d)/120),1.f,6.f);ed.spin=false;
    for(int k=0;k<3;k++) {const float aim=d>0 && skin?h.p[k]:Cam{}.at[k];ed.goal.at[k]+=(aim-ed.goal.at[k])*(d>0?(skin?.3f:0.f):std::min(1.f,ed.goal.zoom<=1.001f?1.f:.25f));}
}
// True: the game must not get this key.
constexpr U hotkey='T';                                        // opens the editor; in it: save and close
bool key(U vk,bool down,Q now) {
    std::lock_guard g(ed.lock);
    if(vk==VK_SHIFT || vk==VK_LSHIFT || vk==VK_RSHIFT) {ed.shift=down;return false;}
    if(vk==VK_CONTROL || vk==VK_LCONTROL || vk==VK_RCONTROL) {ed.ctrl=down;return false;}
    if(vk=='Z' && (ed.ctrl || ed.down[vk])) {if(down && !ed.down[vk]) undoAsked++;ed.down[vk]=down;return true;}
    if(!offline && vk && vk<128 && strchr("FWASDQE",int(vk))) { // the camera's as long as the menu is open
        const bool was=ed.down[vk];ed.down[vk]=down;
        if(!down) {const bool ate=ed.ate[vk];ed.ate[vk]=false;return ate;}
        if(!was) {ed.ate[vk]=true;if(vk=='F') flight(!ed.fly);else ed.free=true;}
        return ed.ate[vk];
    }
    if(vk>=VK_LEFT && vk<=VK_DOWN) { // held, it goes on
        if(!down) {const bool ate=ed.ate[vk];ed.ate[vk]=false;return ate;}
        if(ed.sel<0 || ed.fly || ed.drag) return ed.ate[vk];
        ed.ate[vk]=true;nudge(int(vk-VK_LEFT),now);return true;
    }
    if(vk!=VK_RETURN && vk!=VK_ESCAPE && vk!=VK_BACK && vk!=hotkey) return false;
    const bool again_=ed.down[vk];ed.down[vk]=down;
    if(!down) {const bool ate=ed.ate[vk];ed.ate[vk]=false;return ate;} // the end of a press Windows saw begin goes to it too, or the key stays held for everyone
    if(!again_) ed.ate[vk]=true;
    if(again_ || now-ed.opened<300) return true;     // the press that opened the editor is not one for it
    if(ed.fly && vk!=hotkey) flight(false);else if(vk==VK_BACK) drop(ed.sel);else saveAsked=true;
    return true;
}
bool inFront() {DWORD p{};GetWindowThreadProcessId(GetForegroundWindow(),&p);return p==GetCurrentProcessId();}
bool listening() {return open_ && inFront() && GetTickCount64()-drawnAt<1500;} // not while loading or when another window is in front
bool tapped(bool down,bool ready_,Q now) { // the hotkey, from outside the editor: each press once
    static bool held=false;static Q closed=0;
    if(open_) {closed=now;held=true;return false;}
    if(now-closed<1200 && down) held=true;                    // still held since it closed the editor (a held key repeats)
    if(!down) {held=false;return false;}
    const bool fresh_=!held;held=true;return fresh_ && ready_;
}
LRESULT CALLBACK onMouse(int code,WPARAM m,LPARAM l) {
    if(code!=HC_ACTION || !listening()) return CallNextHookEx(nullptr,code,m,l);
    auto& e=*reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
    if(m==WM_MBUTTONDOWN || m==WM_MBUTTONUP) {camera=m==WM_MBUTTONDOWN;return 1;}
    if(m==WM_MOUSEMOVE) {
        if(camera) return CallNextHookEx(nullptr,code,m,l);
        POINT p{};GetCursorPos(&p);                           // the cursor itself stays, so this is the step
        mouseMove(float(e.pt.x-p.x),float(e.pt.y-p.y));
    } else if(m==WM_LBUTTONDOWN || m==WM_LBUTTONUP) mouseLeft(m==WM_LBUTTONDOWN);
    else if(m==WM_RBUTTONDOWN || m==WM_RBUTTONUP) mouseRight(m==WM_RBUTTONDOWN);
    else if(m==WM_MOUSEWHEEL) mouseWheel(short(HIWORD(e.mouseData)),GetTickCount64());
    return 1;
}
LRESULT CALLBACK onKey(int code,WPARAM m,LPARAM l) {
    if(code==HC_ACTION && listening() && key(reinterpret_cast<const KBDLLHOOKSTRUCT*>(l)->vkCode,m==WM_KEYDOWN || m==WM_SYSKEYDOWN,GetTickCount64())) return 1;
    return CallNextHookEx(nullptr,code,m,l);
}
std::thread hooks,painter;
void paint();
void listen() {
    HMODULE self{};GetModuleHandleExW(6,reinterpret_cast<const wchar_t*>(&note),&self);
    HHOOK a=SetWindowsHookExW(WH_MOUSE_LL,onMouse,self,0),b=SetWindowsHookExW(WH_KEYBOARD_LL,onKey,self,0);
    hooksOn=a && b;
    MSG m;
    while(open_) {
        MsgWaitForMultipleObjects(0,nullptr,FALSE,50,QS_ALLINPUT);
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&m);
    }
    if(a) UnhookWindowsHookEx(a);
    if(b) UnhookWindowsHookEx(b);
    hooksOn=false;
}
void closeEditor() {open_=false;if(hooks.joinable()) hooks.join();if(painter.joinable()) painter.join();}
void openEditor(Q now) {
    if(open_) return;
    closeEditor();                                            // the threads of the last time, long done
    edited=me;body=&bodies[me && !bodies[1].t.empty()];
    std::lock_guard g(ed.lock);
    ed.list=want;ed.sel=-1;ed.slide=ed.drag=ed.pulled=ed.moved=ed.turn=ed.pan=ed.hold=ed.fly=ed.free=ed.look=false;ed.lookX=ed.lookY=0;ed.lens=1;ed.shift=ed.ctrl=ed.down['Z']=false;ed.spin=true;ed.tab=0;ed.cam=ed.goal={};ed.dirty=ed.thumbs=true;ed.wheelAt=0;ed.layerTop=0;ed.opened=now;ed.hint="";
    for(U k:{U(VK_RETURN),U(VK_ESCAPE),U(VK_BACK),hotkey,U('F'),U('W'),U('A'),U('S'),U('D'),U('Q'),U('E'),U(VK_LEFT),U(VK_UP),U(VK_RIGHT),U(VK_DOWN)}) {ed.down[k]=GetAsyncKeyState(int(k))<0;ed.ate[k]=false;}
    applyAsked=saveAsked=camera=false;undoAsked=0;drawnAt=now;open_=true;
    hooks=std::thread(listen);painter=std::thread(paint);
}

#pragma comment(lib,"gdi32.lib")
// --- the painter: draws the figure on its own thread, so the game's frames do not wait for it ---
struct Drawing { int w=0,h=0; std::vector<uint8_t> px; bool fresh=false; } ready;
std::mutex readyLock;
void follow() { // the dragged tattoo goes where the cursor is on the skin
    if(!ed.drag || !ed.pulled || ed.sel<0) return;
    ed.pulled=false;Worn& t=ed.list[size_t(ed.sel)];Hit h;int v=t.view;float x,y;
    if(!hitAt(layout(),ed.x,ed.y,h) || !toView(h.uv,h.kind,t.view,v,x,y)) return;                 // beside the body it stays
    if(v!=t.view) {const float k=body->wide[size_t(t.view)]/body->wide[size_t(v)];t.w*=k;t.h*=k;ed.dx=ed.dy=0;t.view=v;}
    t.x=x-ed.dx;t.y=y-ed.dy;ed.moved=ed.dirty=true;
}
struct Painter {
    Raster r;Cam last;int w=0,h=0;bool drawn=false,fine=false;std::vector<uint8_t> big,px;
    // one step; true if there was something to draw
    bool step(float dt) {
        std::vector<Ink> inks;Cam c;int W,H;bool moved,list;
        {
            std::lock_guard g(ed.lock);
            if(ed.spin) ed.goal.ang+=.55f*dt;
            const float k=1-std::exp(-dt*(ed.turn || ed.pan?28.f:9.f));
            auto go=[&](float& a,float b){a=std::fabs(b-a)<1e-4f?b:a+(b-a)*k;};
            if(!ed.turn && !ed.spin && std::fabs(ed.goal.ang-ed.cam.ang)>3.1416f) ed.cam.ang=ed.goal.ang-std::remainder(ed.goal.ang-ed.cam.ang,6.2831853f); // the short way round
            go(ed.cam.ang,ed.goal.ang);go(ed.cam.tilt,ed.goal.tilt);go(ed.cam.zoom,ed.goal.zoom);for(int i=0;i<3;i++) go(ed.cam.at[i],ed.goal.at[i]);
            follow();
            const Layout l=layout();const float q=std::min({1.f,1024/l.stage.w,1024/l.stage.h});W=std::max(8,int(l.stage.w*q));H=std::max(8,int(l.stage.h*q));c=ed.cam;
            moved=!drawn || W!=w || H!=h || memcmp(&c,&last,sizeof c);list=ed.dirty;ed.dirty=false;
            if(!moved && !list && fine) return false;
            refit();
            for(size_t i=0;i<ed.list.size();i++) {const Worn& t=ed.list[i];if(const Picture* p=t.off?nullptr:find(t.key)) inks.push_back({p,ed.fits[i],int(i)==ed.sel,std::max(t.w,t.h)*body->wide[size_t(t.view)]*c.zoom*float(H)/1.86f,t.grey && p->grey,float(100-t.fade)/100});}
        }
        const int n=moved || list?1:2;                         // at rest: once more, twice as fine
        if(moved || n==2 || r.w!=W*n) raster(c,W*n,H*n,r);
        if(n==2) for(Ink& i:inks) i.dots*=2;
        shade(r,c,inks,n==2?big:px);
        if(n==2) {
            px.resize(size_t(W)*size_t(H)*4);
            for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
                const uint8_t* a=&big[(size_t(y)*2*size_t(W)*2+size_t(x)*2)*4];const uint8_t* q[4]={a,a+4,a+size_t(W)*8,a+size_t(W)*8+4};int s[4]{};
                for(auto p:q) {for(int j=0;j<3;j++) s[j]+=p[j]*p[3];s[3]+=p[3];}
                uint8_t* o=&px[(size_t(y)*size_t(W)+size_t(x))*4];for(int j=0;j<3;j++) o[j]=uint8_t(s[3]?s[j]/s[3]:0);o[3]=uint8_t(s[3]/4);
            }
        }
        fine=n==2;drawn=true;last=c;w=W;h=H;
        std::lock_guard g(readyLock);ready.w=W;ready.h=H;ready.px=px;ready.fresh=true;return true;
    }
};
void paint() {
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    Painter p;Q was=GetTickCount64();
    while(open_) {const Q now=GetTickCount64();const bool did=GetTickCount64()-drawnAt<1500 && p.step(std::min(.1f,float(now-was)/1000));was=now;Sleep(did?8:12);}
}

std::vector<uint8_t> strip;
U figureId{},stripId{},layerId{},signId{};
std::vector<Q> layered;                                       // whose pictures the layers' canvas has
int cw,ch,refused{};
constexpr float paper[3]={.78f,.71f,.60f},cyan[3]={.36f,.83f,.94f};
void composeRow() { // the pictures of the page on squares of paper
    strip.assign(size_t(small)*small*perPage*4,0);
    for(int n=0;n<perPage && size_t(ed.top+n)<shelf.size();n++) for(int y=0;y<small;y++) for(int x=0;x<small;x++) {
        const auto& of=shelf[size_t(ed.top+n)].pics;                // of several the first four, two by two
        const size_t q=of.size()>1?size_t(x*2/small+y*2/small*2):0;static const uint8_t none[4]{};
        const auto part=[&](int v){return of.size()>1?v*2%small:v;};
        uint8_t* d=&strip[(size_t(y)*small*perPage+size_t(n)*small+size_t(x))*4];const uint8_t* s=q<of.size()?&pictures[size_t(of[q])].tiny[size_t(part(y)*small+part(x))*4]:none;
        for(int i=0;i<3;i++) d[i]=uint8_t((float(s[i]*s[3])+paper[i]*255*float(255-s[3]))/255);
        d[3]=255;
    }
}
constexpr int chip=64,chips=8;                                // of a picture in the list of layers; so many side by side on their canvas
void composeLayers(std::vector<uint8_t>& px) {
    px.assign(size_t(chip)*chips*chip*chips*4,0);
    for(size_t n=0;n<layered.size() && n<size_t(chips*chips);n++) if(const Picture* p=find(layered[n])) for(int y=0;y<chip;y++) for(int x=0;x<chip;x++) {
        uint8_t* d=&px[(size_t(int(n)/chips*chip+y)*chip*chips+size_t(int(n)%chips*chip+x))*4];int s[4]{};
        for(int k=0;k<4;k++) {const uint8_t* q=&p->tiny[size_t((y*2+k/2)*small+x*2+k%2)*4];for(int i=0;i<3;i++) s[i]+=q[i]*q[3];s[3]+=q[3];}
        for(int i=0;i<3;i++) d[i]=uint8_t((float(s[i])+paper[i]*255*float(1020-s[3]))/1020);
        d[3]=255;
    }
}
static_assert(mostWorn<=chips*chips);
// Words and slanted shapes: drawn here once each onto one canvas, shown by cutting it out of there. The overlay has neither
// the game's narrow letters nor anything slanted; Windows' own Bahnschrift is close to the letters.
struct Sheet {
    static constexpr int side_=1024;
    struct At { int x,y,w,h; bool up=false; };                // up: the canvas has it
    std::map<std::string,At> have;std::vector<uint8_t> px;int x=0,y=0,row=0;bool fresh=false;U id=0;
    void uploaded() {fresh=false;for(auto& a:have) a.second.up=true;}
    At* room(const std::string& key,int w,int h) {
        if(w>side_ || h>side_) return nullptr;
        if(x+w>side_) {x=0;y+=row+1;row=0;}
        if(px.empty() || y+h>side_) {have.clear();px.assign(size_t(side_)*side_*4,0);x=y=row=0;} // full: from the beginning
        At a{x,y,w,h};x+=w+1;row=std::max(row,h);fresh=true;return &(have[key]=a);
    }
    void dot(const At& a,int i,int j,int white,int cover) {uint8_t* q=&px[(size_t(a.y+j)*side_+size_t(a.x+i))*4];q[0]=q[1]=q[2]=uint8_t(white);q[3]=uint8_t(cover);}
    template<class F> const At* shape(const std::string& key,int w,int h,F in) {
        if(const auto f=have.find(key);f!=have.end()) return &f->second;
        At* a=room(key,w,h);if(!a) return nullptr;
        for(int j=0;j<h;j++) for(int i=0;i<w;i++) {int n=0;for(int k=0;k<16;k++) n+=in((float(i)+(float(k%4)+.5f)/4)/float(w),(float(j)+(float(k/4)+.5f)/4)/float(h));dot(*a,i,j,255,n*255/16);}
        return a;
    }
    const At* word(const char* t,int size,bool rim) { // capitals, height of the line; rim: a black edge round them
        const std::string key=std::string(t)+'\n'+std::to_string(size)+(rim?"r":"");
        if(const auto f=have.find(key);f!=have.end()) return &f->second;
        wchar_t w[200];int n=MultiByteToWideChar(CP_UTF8,0,t,-1,w,200)-1;if(n<=0) return nullptr;
        CharUpperBuffW(w,DWORD(n));
        const int pad=rim?std::max(2,size/14):1;HDC dc=CreateCompatibleDC(nullptr);
        HFONT f=CreateFontW(-size,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Bahnschrift SemiBold Condensed");
        const auto f0=SelectObject(dc,f);SIZE z{};GetTextExtentPoint32W(dc,w,n,&z);
        const int W=std::min(int(z.cx)+2*pad,side_),H=int(z.cy)+2*pad;BITMAPINFO bi{{sizeof(BITMAPINFOHEADER),W,-H,1,32,BI_RGB,0,0,0,0,0},{}};void* bits{};
        HBITMAP m=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);At* a=m?room(key,W,H):nullptr;
        if(a) {
            const auto m0=SelectObject(dc,m);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));TextOutW(dc,pad,pad,w,n);GdiFlush();
            const uint8_t* q=static_cast<const uint8_t*>(bits);auto ink=[&](int i,int j){return i<0 || j<0 || i>=W || j>=H?0:int(q[(j*W+i)*4+1]);};
            for(int j=0;j<H;j++) for(int i=0;i<W;i++) {
                const int c=ink(i,j);int e=c;
                if(rim) for(int v=-pad;v<=pad;v++) for(int u=-pad;u<=pad;u++) if(u*u+v*v<=pad*pad) e=std::max(e,ink(i+u,j+v));
                dot(*a,i,j,rim?(e?c*255/e:0):255,e);
            }
            SelectObject(dc,m0);
        }
        SelectObject(dc,f0);DeleteObject(f);if(m) DeleteObject(m);
        DeleteDC(dc);return a;
    }
} letters;
void VISE_CALL draw(void*,const vise_draw_api_v1* d) {
    if(!d || d->size<sizeof(vise_draw_api_v1)) return;
    auto free=[&](U& id){if(id) d->destroy_canvas(d->ctx,id);id=0;};
    if(!open_ || views.empty()) {free(figureId);free(stripId);free(letters.id);free(layerId);free(signId);layered.clear();return;}
    drawnAt=GetTickCount64();
    if(d->viewport_width<320 || d->viewport_height<200) return;
    std::lock_guard g(ed.lock);
    if(ed.W!=d->viewport_width || ed.H!=d->viewport_height) {ed.x*=d->viewport_width/ed.W;ed.y*=d->viewport_height/ed.H;ed.W=d->viewport_width;ed.H=d->viewport_height;}
    const Layout l=layout();const float s=l.s;const Rect& p=l.panel;
    if(!letters.id) {letters.id=d->create_canvas(d->ctx,Sheet::side_,Sheet::side_);letters.fresh=true;}
    if(letters.fresh && letters.id && !letters.px.empty()) if(d->update_canvas(d->ctx,letters.id,letters.px.data(),letters.px.size(),Sheet::side_*4)) letters.uploaded();
    auto box=[&](const Rect& r,const float* c,float A,float round=0){d->draw_rect(d->ctx,r.x,r.y,r.w,r.h,c[0],c[1],c[2],A,round*s);};
    auto cut=[&](const Sheet::At* a,float x,float y,const float* c,float A,float k=1){ // a piece of the canvas; one made just now shows from the next frame
        if(!a || !a->up || !letters.id) return;
        x=std::round(x);y=std::round(y);const float all=float(Sheet::side_)*k;
        d->push_clip_rect(d->ctx,x,y,float(a->w)*k,float(a->h)*k);d->draw_canvas(d->ctx,letters.id,x-float(a->x)*k,y-float(a->y)*k,all,all,c[0],c[1],c[2],A);d->pop_clip_rect(d->ctx);
    };
    constexpr float white[3]={1,1,1},black[3]={.05f,.05f,.07f},grey[3]={.36f,.36f,.42f},dim[3]={.74f,.74f,.80f},plate[3]={.13f,.13f,.17f},lit[3]={.24f,.24f,.31f},red[3]={1,.33f,.36f};
    auto text=[&](float x,float y,const char* t,float size,const float* c,float align=0,bool rim=false,float most=1e9f){ // y: the middle of the line; returns the width
        const auto* a=letters.word(t,std::max(8,int(size*s+.5f)),rim);if(!a) return 0.f;
        const float k=std::min(1.f,most/float(a->w)),w=float(a->w)*k;cut(a,x-w*align,y-float(a->h)*k/2,c,1,k);return w;
    };
    auto slab=[&](Rect r,const float* c,float A,bool edge){ // leaning to the right, as the game's tabs
        r={std::round(r.x),std::round(r.y),std::round(r.w),std::round(r.h)};const int k=std::max(2,int(r.h*.2f)),h=int(r.h);const std::string n=std::to_string(h);
        cut(letters.shape("\1l"+n,k,h,[](float x,float y){return x+y>1;}),r.x,r.y,c,A);cut(letters.shape("\1r"+n,k,h,[](float x,float y){return x+y<1;}),r.x+r.w-float(k),r.y,c,A);
        box({r.x+float(k),r.y,r.w-2*float(k),r.h},c,A);
        if(edge) {const float X[4]={r.x+float(k),r.x+r.w,r.x+r.w-float(k),r.x},Y[4]={r.y,r.y,r.y+r.h,r.y+r.h};for(int i=0;i<4;i++) d->draw_line(d->ctx,X[i],Y[i],X[(i+1)%4],Y[(i+1)%4],grey[0],grey[1],grey[2],1,std::max(1.f,1.5f*s));}
    };
    auto key_=[&](const Rect& r,const char* t,bool full,float size){const bool over=r.has(ed.x,ed.y);slab(r,full?white:over?lit:plate,full?1.f:.92f,!full);text(r.x+r.w/2,r.y+r.h/2,t,size,full?black:white,.5f);};
    static const char* const help[2][4][9]={{{"ЛКМ","крутить","ПКМ","двигать","Колесо","ближе",nullptr},{"ЛКМ","тащить","Колесо","размер","Shift+колесо","наклон","ПКМ","убрать",nullptr},{"W S A D Q E","лететь","Shift","быстрее","Мышь","поворот","F","курсор",nullptr},{"ЛКМ","крутить","ПКМ","двигать","Колесо","ближе","W S A D Q E","лететь",nullptr}},
        {{"LMB","turn","RMB","move","Wheel","closer",nullptr},{"LMB","drag","Wheel","size","Shift+wheel","tilt","RMB","take off",nullptr},{"W S A D Q E","fly","Shift","faster","Mouse","look","F","cursor",nullptr},{"LMB","turn","RMB","move","Wheel","closer","W S A D Q E","fly",nullptr}}};
    auto hands=[&](const char* const* t,float x,float y){ // keys and what they do now; returns the end
        for(;*t;t+=2) {
            const auto* a=letters.word(t[0],int(18*s+.5f),false);const float w=(a?float(a->w):30*s)+12*s;
            box({x,y-13*s,w,26*s},white,1,6);text(x+w/2,y,t[0],18,black,.5f);x+=w+7*s;x+=text(x,y,t[1],19,white)+16*s;
        }
        return x;
    };
    d->draw_rect_gradient(d->ctx,p.x,p.y,p.w,p.h,.17f,.155f,.215f,.97f,.055f,.05f,.075f,.97f,VISE_GRADIENT_VERTICAL);
    {
        std::lock_guard r(readyLock);
        if(ready.fresh) {
            if(figureId && (cw!=ready.w || ch!=ready.h)) free(figureId);
            cw=ready.w;ch=ready.h;if(!figureId) figureId=d->create_canvas(d->ctx,U(cw),U(ch));
            ready.fresh=!figureId || !d->update_canvas(d->ctx,figureId,ready.px.data(),ready.px.size(),U(cw)*4);
        }
    }
    const Rect& f=l.stage;
    // A lost canvas (new graphics device) is made again.
    if(figureId) refused=d->draw_canvas(d->ctx,figureId,f.x,f.y,f.w,f.h,1,1,1,1)?0:refused+1;
    if(refused>120) {free(figureId);free(stripId);free(letters.id);free(layerId);free(signId);layered.clear();refused=0;std::lock_guard r(readyLock);ready.fresh=ready.w>0;}
    if(ed.thumbs || !stripId) {
        composeRow();if(!stripId) stripId=d->create_canvas(d->ctx,small*perPage,small);
        ed.thumbs=!stripId || !d->update_canvas(d->ctx,stripId,strip.data(),strip.size(),small*perPage*4);
    }
    // the label, the name of the tattoo under the cursor or in hand, and what there is to say
    int over=l.row.has(ed.x,ed.y)?ed.top+int((ed.x-l.row.x)/l.cell.w):-1;if(over>=int(shelf.size())) over=-1;
    int named=over;if(named<0 && ed.sel>=0) for(int i=int(shelf.size())-1;i>=0;i--) if(has(shelf[size_t(i)],ed.list[size_t(ed.sel)].key)) {named=i;break;}
    const char* const label=edited?tr("Тату Джейсона","Jason's tattoos"):tr("Тату Люсии","Lucia's tattoos");
    if(!offline) for(int i=0;i<3;i++) box({p.x+p.w/2-22*s,p.y+(646+float(i)*6)*s,44*s,std::max(1.f,2*s)},l.grip.has(ed.x,ed.y) || ed.hold?cyan:grey,1); // to drag the menu by
    {const auto* a=letters.word(label,int(24*s+.5f),false);const Rect q{p.x+24*s,p.y+652*s,(a?float(a->w):90*s)+18*s,34*s};box(q,cyan,1);text(q.x+q.w/2,q.y+q.h/2,label,24,black,.5f);}
    const Item* several=over>=0 && shelf[size_t(over)].pics.size()>1?&shelf[size_t(over)]:nullptr;
    const char* say=*ed.hint?ed.hint:menuUp?tr("Закрой меню F4","Close the F4 menu"):several?wears(*several)?tr("Нажми, чтобы снять","Click to take it off"):several->set?tr("Нажми: ляжет на всё тело","Click: goes on the whole body"):tr("Нажми: ляжет на руки","Click: goes on the arms"):pictures.empty()?tr("Положи картинки в папку и перезапусти игру","Put pictures in the folder and restart the game"):ed.hold || l.grip.has(ed.x,ed.y)?tr("Тяни мышкой: меню подвинется","Drag to move the menu"):tr("Всё сохраняется само","Everything saves itself");
    text(p.x+p.w-24*s,p.y+669*s,say,20,*ed.hint || menuUp || several?cyan:dim,1);
    text(p.x+22*s,p.y+720*s,named>=0?shelf[size_t(named)].name.c_str():tr(tabs[ed.tab].name,tabs[ed.tab].en),48,white,0,true,p.w-46*s);
    for(int n=0;n<perPage;n++) {
        const size_t i=size_t(ed.top+n);if(i>=shelf.size()) break;
        const float a=std::round(108*s),e=std::max(2.f,std::round(4*s));const Rect q{std::round(l.cell.x+l.cell.w*float(n)+(l.cell.w-a)/2),std::round(l.cell.y+(l.cell.h-a)/2),a,a};
        if(int(i)==named) box({q.x-e,q.y-e,a+2*e,a+2*e},white,1);
        d->push_clip_rect(d->ctx,q.x,q.y,a,a);d->draw_canvas(d->ctx,stripId,q.x-a*float(n),q.y,a*perPage,a,1,1,1,1);d->pop_clip_rect(d->ctx);
        const int c=int(24*s); // a corner in the label's colour: it is worn
        if(wears(shelf[i])) cut(letters.shape("\1c"+std::to_string(c),c,c,[](float x,float y){return x>y;}),q.x+a-float(c),q.y,cyan,1);
    }
    if(const int all=int(shelf.size());all>perPage) {const float w=l.row.w,k=float(perPage)/float((all-1)/perPage*perPage+perPage);box({l.row.x+w*float(ed.top)/float(perPage)*k,p.y+877*s,w*k,6*s},grey,1,3);}
    for(int i=0;i<int(std::size(tabs));i++) {const float w=l.tabs.w/float(std::size(tabs));key_({l.tabs.x+w*float(i),l.tabs.y,w-1*s,l.tabs.h},tr(tabs[i].name,tabs[i].en),i==ed.tab,23);}
    for(int i=0;i<BUTTONS;i++) if(shown(i)) {
        const Rect& b=l.button[i];
        if(i==BACK || i==NEXT) text(b.x+b.w/2,b.y+b.h/2,caption[english][i],40,b.has(ed.x,ed.y)?cyan:white,.5f,true);
        else if(i<=GO_DOWN) {
            key_(b,"",false,20);const int z=std::max(8,int(20*s));static const char* const id[4]={"\1gl","\1u","\1gr","\1d"};
            cut(letters.shape(id[i]+std::to_string(z),z,z,[&](float x,float y){const float a=i%2?x:y,c=i==GO_LEFT?x:i==GO_RIGHT?1-x:i==GO_UP?y:1-y;return c<.78f && c-.2f>std::fabs(a-.5f)*1.3f;}),b.x+(b.w-float(z))/2,b.y+(b.h-float(z))/2,b.has(ed.x,ed.y)?cyan:white,1);
        } else key_(b,caption[english][i],i==SAVE || (i==SPIN && ed.spin) || (i==FLY && ed.fly) || (i==LAYERS && ed.layers) || (i==LIVE && beside && !ed.free) || (i==GREY && ed.list[size_t(ed.sel)].grey) || i==PLAY || i==(edited?HIM:HER),i>=HER?24.f:21.f);
    }
    if(ed.sel>=0) { // how much skin shows through the chosen one
        const Rect& q=l.fade;const int v=ed.list[size_t(ed.sel)].fade;const float w=q.w-16*s,x=q.x+8*s,y=q.y+35*s,k=w*float(v)/fadeMost;const bool here=ed.slide || q.has(ed.x,ed.y);char t[60];
        sprintf_s(t,tr("Прозрачность %d%%","Transparency %d%%"),v);box(q,plate,.92f,4);text(q.x+q.w/2,q.y+14*s,t,19,white,.5f,false,w);
        box({x,y-2*s,w,4*s},grey,1,2);box({x,y-2*s,k,4*s},cyan,1,2);box({x+k-6*s,y-8*s,12*s,16*s},here?cyan:white,1,4);
    }
    if(!signId) if(signId=d->create_canvas(d->ctx,signW,signH);signId && !d->update_canvas(d->ctx,signId,reinterpret_cast<const uint8_t*>(sign),sizeof sign,signW*4)) free(signId);
    if(signId) d->draw_canvas(d->ctx,signId,std::round(p.x+(offline?940:104)*s),std::round(p.y+(offline?9:14)*s),54*s*signW/signH,54*s,1,1,1,1);
    // the layers, and what the hands can do now
    if(ed.layers) {
        std::vector<Q> keys;for(auto& t:ed.list) keys.push_back(t.key);
        if(!keys.empty() && (!layerId || keys!=layered)) {
            static std::vector<uint8_t> px;layered=keys;composeLayers(px);if(!layerId) layerId=d->create_canvas(d->ctx,chip*chips,chip*chips);
            if(!layerId || !d->update_canvas(d->ctx,layerId,px.data(),px.size(),chip*chips*4)) layered.clear();
        }
        const auto rows=rows_();const Rect& q=l.layers;d->draw_rect_gradient(d->ctx,q.x,q.y,q.w,q.h,.17f,.155f,.215f,.97f,.055f,.05f,.075f,.97f,VISE_GRADIENT_VERTICAL);
        text(q.x+14*s,q.y+27*s,tr("Слои","Layers"),30,white);text(q.x+q.w-14*s,q.y+28*s,keys.empty()?tr("Пока пусто","Empty so far"):rows.size()>size_t(rowsMost)?tr("Колесо: ещё слои","Wheel: more layers"):tr("Верхний лежит сверху","The first is on top"),18,dim,1);
        const int all=int(rows.size());
        if(all>rowsMost) {const float H=44*float(rowsMost)*s/float(all);box({q.x+q.w-6*s,q.y+52*s+H*float(l.top),4*s,H*float(rowsMost)},cyan,.9f,2);} // how far down the list is
        for(int n=l.top;n<std::min(all,l.top+rowsMost);n++) {
            const int i=rows[size_t(n)].back();const Worn& t=ed.list[size_t(i)];const Rect w=l.layer(n);const bool mine_=std::find(rows[size_t(n)].begin(),rows[size_t(n)].end(),ed.sel)!=rows[size_t(n)].end();const bool here=w.has(ed.x,ed.y);const float c=std::round(36*s),A=t.off?.35f:1.f;
            box(w,mine_?grey:here?lit:plate,.92f,4);
            if(layerId && !layered.empty()) {const float x=std::round(w.x+4*s),y=std::round(w.y+3*s);d->push_clip_rect(d->ctx,x,y,c,c);d->draw_canvas(d->ctx,layerId,x-c*float(i%chips),y-c*float(i/chips),c*chips,c*chips,1,1,1,A);d->pop_clip_rect(d->ctx);}
            const Picture* p2=find(t.key);if(p2) text(w.x+48*s,w.y+w.h/2,p2->name.c_str(),20,t.off?grey:white,0,false,w.w-190*s);
            for(int part=1;part<5;part++) {
                const Rect m=l.mark(n,part);const int z=std::max(8,int(m.w*.7f));if((part==2 && !n) || (part==3 && n==all-1)) continue;
                const std::string id=std::to_string(z);
                const auto* a=part==1?letters.shape((t.off?"\1x":"\1e")+id,z,z,[&](float x,float y){const float e=.36f*(1-(2*x-1)*(2*x-1)),v=std::fabs(y-.5f);return (v<e && (v>e-.09f || (!t.off && std::hypot(x-.5f,y-.5f)<.14f))) || (t.off && std::fabs(x-y)<.06f);})
                    :part==4?letters.shape("\1b"+id,z,z,[](float x,float y){ // a lid with its handle, a can with two slits
                        const float a=std::fabs(x-.5f),half=.33f-.07f*(y-.32f)/.63f;return (y>.12f && y<.23f && a<.42f) || (y>.02f && y<=.12f && a<.17f && (y<.08f || a>.1f)) || (y>.3f && y<.96f && a<half && !(y>.42f && y<.86f && a>.07f && a<.15f));})
                    :part==2?letters.shape("\1u"+id,z,z,[](float x,float y){return y<.78f && y-.2f>std::fabs(x-.5f)*1.3f;}):letters.shape("\1d"+id,z,z,[](float x,float y){return y>.22f && .8f-y>std::fabs(x-.5f)*1.3f;});
                cut(a,m.x+(m.w-float(z))/2,m.y+(m.h-float(z))/2,m.has(ed.x,ed.y)?part==4?red:cyan:part==1 && t.off?dim:white,1);
            }
        }
    }
    hands(help[english][ed.fly?2:ed.sel>=0?1:offline?0:3],p.x+24*s,p.y+967*s);
    if(ed.fly) return;                                        // no cursor while the mouse looks round
    const int c=std::max(8,int(30*s));auto arrow=[](float X,float Y){return X<Y && Y<(X<.28f?1-X*.96f:.73f);}; // the cursor, dark under light
    const auto* a=letters.shape("\1a"+std::to_string(c),c,c,arrow);
    for(int k=0;k<8;k++) {constexpr int dx[8]={-1,1,0,0,-1,1,-1,1},dy[8]={0,0,-1,1,-1,-1,1,1};cut(a,ed.x+float(dx[k])*2*s,ed.y+float(dy[k])*2*s,black,1);}
    cut(a,ed.x,ed.y,white,1);
}

// --- F4 menu, public vise-menu extension ABI 1.0; its callbacks never call the game ---
using Status=vise_status_t;
struct Menu {
    U size; uint16_t major,minor;
    Status (*page)(const char*,const char*,const char*,Q*);
    Status (*unpage)(Q);
    Status (*action)(const char*,const char*,const char*,void(*)(void*),void*,Q*);
    Status (*toggle)(const char*,const char*,const char*,int,void(*)(void*,int),void*,Q*);
    Status (*remove)(Q);
};
enum { EDIT,OFF,ROWS };
const char* const names[2][ROWS]={{"Открыть редактор","Снять все"},{"Open the editor","Take all off"}};
const char* const about[2][ROWS]={{"Свои тату мышкой, вне тату-салона. Быстро: клавиша T","Свои тату того, кем играешь; тату из салона останутся"},
                                 {"Your own tattoos by mouse, without the parlour. Quick: key T","Your own ones of whom you play; those of the parlour stay"}};
const Menu* menu{};
Q page{}, rows[ROWS]{}, nextMenu{};
std::atomic<int> asked[ROWS]{},gone[2]{};                     // gone: all of hers, all of his, from the other mod
void VISE_CALL press(void* row) {asked[reinterpret_cast<Q>(row)]++;}
const Menu* lookup() {
    HMODULE mod=GetModuleHandleW(L"vise-menu.asi");
    auto get=mod?reinterpret_cast<const Menu*(*)()>(reinterpret_cast<void*>(GetProcAddress(mod,"vise_menu_get_ext_v1"))):nullptr;
    auto m=get?get():nullptr;
    return m && m->major==1 && m->size>=sizeof(Menu) && m->page && m->unpage && m->action && m->remove ? m : nullptr;
}
void unmount() {
    if(menu && menu==lookup()) {
        for(Q r:rows) if(r) menu->remove(r);
        if(page) menu->unpage(page);
    }
    menu=nullptr;page=0;for(Q& r:rows) r=0;
}
void mount(Q now) {
    if(now<nextMenu) return;
    nextMenu=now+1500;
    auto m=lookup();
    if(menu==m) return;
    menu=nullptr;page=0;for(Q& r:rows) r=0;
    if(!m) return;
    menu=m;
    bool ok=m->page("my_tattoo","Skindicate",tr("Свои рисунки на теле Люсии и Джейсона","Your own pictures on Lucia and Jason"),&page)==VISE_OK;
    for(Q i=0;ok && i<ROWS;i++) ok=m->action("my_tattoo",names[english][i],about[english][i],press,reinterpret_cast<void*>(i),&rows[i])==VISE_OK;
    if(ok) note("F4 menu page added");
    else {unmount();note("the F4 menu refused the page",VISE_LOG_WARN);nextMenu=now+60000;}
}

// --- the person played, as the game draws her or him: a camera of the script goes round her the way the figure is turned ---
// The natives are those of VISE's own freecam.luau; angles are radians, only the lens is in degrees. A vector takes two cells.
constexpr Q camMake=0xD81D29F467466460, camEnd=0x2802AEBAB1981F49, camThere=0x89B028FBEAC52BA8, camUse=0x1B6BD1B0CCD7EE98, camAt=0x611B6219061182BE, camTurn=0xF52878E69C20597E, camLens=0x77262BD6D89991A6,
            whereIs=0x6C660BB25792A0F9, headingOf=0x91D0AAF83DCF226A, boneNo=0x3893EDB145357016, boneAt=0xCB97E35A7D305AF1;
constexpr U joaat(const char* t) {U h=0;for(;*t;t++) {h+=U(*t>='A' && *t<='Z'?*t+32:*t);h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;return h+(h<<15);}
struct V3 { float x=0,y=0,z=0;
    V3 operator+(V3 b) const {return {x+b.x,y+b.y,z+b.z};} V3 operator-(V3 b) const {return {x-b.x,y-b.y,z-b.z};} V3 operator*(float k) const {return {x*k,y*k,z*k};}
    float dot(V3 b) const {return x*b.x+y*b.y+z*b.z;} V3 cross(V3 b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};} float size() const {return std::sqrt(dot(*this));}
};
Q two(float a,float b=0) {Q q=0;memcpy(&q,&a,4);memcpy(reinterpret_cast<uint8_t*>(&q)+4,&b,4);return q;}
V3 vec(const Pair& p) {V3 v;memcpy(&v.x,&p.lo,8);memcpy(&v.z,&p.hi,4);return v;}
struct View3 { V3 from; float pitch=0,yaw=0,lens=50; };
// The figure stands with the arms spread, she does not: a place on an arm is looked for on her arm, and the look turns with it.
View3 lookAt(const Cam& c,float free_,float W,float H,V3 feet,float heading,const V3 arm[2][3],bool arms) {
    const V3 front{-std::sin(heading),std::cos(heading),0},left{-std::cos(heading),-std::sin(heading),0},up{0,0,1};
    auto world=[&](V3 v){return left*v.x+up*v.y+front*v.z;};
    const float ca=std::cos(c.ang),sa=std::sin(c.ang),ct=std::cos(c.tilt),st=std::sin(c.tilt);
    V3 mark_=feet+world({c.at[0],c.at[1],c.at[2]}),back=world({-sa*ct,st,ca*ct}); // back: from her to the eye
    const float out=std::fabs(c.at[0]);
    if(arms && out>.2f && c.at[1]>.15f && c.at[1]<.6f) {
        const V3* a=arm[c.at[0]>0?0:1];const bool low=out>.38f;const float k=std::min(low?(out-.38f)/.22f:(out-.17f)/.21f,1.3f);
        const V3 bone=a[low?2:1]-a[low?1:0];const float n=bone.size();
        if(n>.05f && n<.6f) {
            mark_=a[low?1:0]+bone*k;
            // The top of a spread arm is the outer side of a hanging one: seen from above, the eye goes outwards as far as the arm hangs.
            // It never turns with the arm itself: a bent one put the eye below her, and the mouse worked the wrong way round.
            const V3 out_=left*(c.at[0]>0?1.f:-1.f),round_=world({-sa,0,ca});const float hang=std::clamp(-bone.z/n,0.f,1.f);
            if(st>0) {back=round_*ct+out_*(st*.94f*hang*std::clamp(1+round_.dot(out_),0.f,1.f))+up*(st*std::max(.35f,std::sqrt(1-hang*hang)));back=back*(1/back.size());}
        }
    }
    // The eye stays where the figure is seen from; the camera only turns aside until she stands beside the menu. A narrow lens (36 degrees) keeps her from leaning then.
    // shortcut: walls between her and the eye are not looked for, look for them when somebody opens the menu in a closet
    View3 v;const float metres=2.05f/std::max(c.zoom,.3f),tan0=.325f,far_=std::max(metres/(2*tan0),.45f),tanY=std::clamp(metres/(2*far_),.05f,.7f);
    v.lens=2*std::atan(tanY)*57.29578f;
    const float side_=(free_-W/2)/(H/2)*tanY,n=std::sqrt(1+side_*side_),steep=.98f/n;
    if(std::fabs(back.z)>steep) { // nearly from above: no turn aside would do
        float flat=std::hypot(back.x,back.y);if(flat<.02f) {back.x=-std::sin(heading-c.ang);back.y=std::cos(heading-c.ang);flat=1;}
        const float k=std::sqrt(1-steep*steep)/flat;back={back.x*k,back.y*k,back.z>0?steep:-steep};
    }
    v.from=mark_+back*(far_*n);v.from.z=std::max(v.from.z,feet.z-.9f); // not under the floor
    V3 see=mark_-v.from;see=see*(1/std::max(see.size(),.01f));
    v.pitch=std::asin(std::clamp(see.z*n,-.98f,.98f));
    v.yaw=std::atan2(-see.x,see.y)+std::atan2(side_,std::cos(v.pitch));
    return v;
}
extern bool freeOn;
U liveCam{};Cam liveEye;int armBones[2][3]{};
void liveOff() {
    freeOn=false;if(!liveCam) return;
    ask(camUse,{0,1,300,1,0,0});if(yes(camThere,{liveCam})) ask(camEnd,{liveCam,0});
    liveCam=0;
}
float freeMiddle(const Layout& l) { // the middle of the widest part of the screen beside the menu
    float a=std::max(0.f,l.panel.x),b=std::min(ed.W,l.panel.x+l.panel.w);
    if(ed.layers) {a=std::max(0.f,std::min(a,l.layers.x));b=std::min(ed.W,std::max(b,l.layers.x+l.layers.w));}
    return ed.W-b>=a?(b+ed.W)/2:a/2;
}
struct Stand { V3 at;float heading=0;V3 arm[2][3];bool arms=true; }; // where the one played stands, and the arms
bool stand(const Pair& p,Stand& o) {
    o.at=vec(ask(whereIs,{p.lo,p.hi,1}));{const Pair h=ask(headingOf,{p.lo,p.hi});memcpy(&o.heading,&h.lo,4);}
    if(!within(o.heading,-10,10) || !within(o.at.x,-1e5f,1e5f) || !within(o.at.y,-1e5f,1e5f) || !within(o.at.z,-1e4f,1e4f)) return false;
    static constexpr U joints[2][3]={{joaat("SKEL_L_UpperArm"),joaat("SKEL_L_Forearm"),joaat("SKEL_L_Hand")},{joaat("SKEL_R_UpperArm"),joaat("SKEL_R_Forearm"),joaat("SKEL_R_Hand")}};
    for(int a=0;a<2;a++) for(int i=0;i<3;i++) {
        if(!liveCam) armBones[a][i]=int(ask(boneNo,{p.lo,p.hi,joints[a][i]},{~Q(0),0}).lo);
        if(armBones[a][i]<0) {o.arms=false;continue;}
        o.arm[a][i]=vec(ask(boneAt,{p.lo,p.hi,Q(armBones[a][i])}));o.arms&=(o.arm[a][i]-o.at).size()<1.5f;
    }
    return true;
}
View3 lastView;                                               // what the camera shows
void aim(const View3& v,bool arms) {
    lastView=v;
    static bool told=false;
    if(!liveCam) {
        liveCam=U(ask(camMake,{joaat("DEFAULT_SCRIPTED_CAMERA"),two(v.from.x,v.from.y),two(v.from.z),two(v.pitch,0),two(v.yaw),two(v.lens),1,2}).lo);
        if(!liveCam) {if(!told) note("the game gave no camera, only the figure is shown",VISE_LOG_WARN);told=true;return;}
        ask(camUse,{1,1,300,1,0,0});
        if(!told) note(arms?"the camera shows the person played":"the camera shows the person played, the arms' bones were not found");
        told=true;
    }
    ask(camAt,{liveCam,two(v.from.x,v.from.y),two(v.from.z),0});ask(camTurn,{liveCam,two(v.pitch,0),two(v.yaw),2,0});ask(camLens,{liveCam,two(v.lens)});
}
View3 freeView;V3 freeSpeed;bool freeOn=false;                // the free camera: starts from the picture there is
constexpr Q playAt=0xF467A691A6ACDFDF, playTurn=0xA7D6A859FDAD2D4A, playLens=0x311391AF095691A5; // the game's own camera behind the one played
void flyStep(const Stand& o,float dt) {
    V3 go_;float quick,W,H;
    {
        std::lock_guard g(ed.lock);W=ed.W;H=ed.H;auto k=[](int a,int b){return float(ed.down[a])-float(ed.down[b]);};go_={k('D','A'),k('W','S'),k('E','Q')};quick=ed.shift?6.f:1.8f;
        if(!freeOn) {
            freeSpeed={};freeOn=true;
            if(liveCam) freeView=lastView;
            else {
                const V3 turned=vec(ask(playTurn,{2}));const Pair lens_=ask(playLens);freeView.from=vec(ask(playAt));freeView.pitch=std::clamp(turned.x,-1.5f,1.5f);freeView.yaw=turned.z;memcpy(&freeView.lens,&lens_.lo,4);
                if(!((freeView.from-o.at).size()<30) || !within(turned.x,-7,7) || !within(turned.z,-7,7) || !within(freeView.lens,10,120)) freeView=lookAt(ed.cam,freeMiddle(layout()),W,H,o.at,o.heading,o.arm,o.arms);
            }
        }
        const float turn_by=.0022f*std::clamp(freeView.lens/50,.2f,1.f);
        freeView.yaw=std::remainder(freeView.yaw-ed.lookX*turn_by,6.2831853f);freeView.pitch=std::clamp(freeView.pitch-ed.lookY*turn_by,-1.5f,1.5f);freeView.lens=std::clamp(freeView.lens*ed.lens,8.f,85.f);
        ed.lookX=ed.lookY=0;ed.lens=1;
    }
    const float cp=std::cos(freeView.pitch);const V3 ahead{-std::sin(freeView.yaw)*cp,std::cos(freeView.yaw)*cp,std::sin(freeView.pitch)},right{std::cos(freeView.yaw),std::sin(freeView.yaw),0};
    V3 want_=right*go_.x+ahead*go_.y+V3{0,0,go_.z};if(const float n=want_.size();n>1) want_=want_*(1/n);
    freeSpeed=freeSpeed+(want_*quick-freeSpeed)*(1-std::exp(-dt*9));freeView.from=freeView.from+freeSpeed*dt;
    if(const V3 far_=freeView.from-o.at;far_.size()>40) freeView.from=o.at+far_*(40/far_.size()); // the game keeps only what is round her loaded
    aim(freeView,o.arms);
}
void liveStep() {
    static std::chrono::steady_clock::time_point last;const auto t=std::chrono::steady_clock::now();const float dt=std::clamp(std::chrono::duration<float>(t-last).count(),.001f,.1f);last=t;
    Pair p;if(!her(p)) {liveOff();return;}
    if(liveCam && !yes(camThere,{liveCam})) liveCam=0;        // the game took it
    Stand o;if(!stand(p,o)) {liveOff();return;}
    Cam to_;float mid,W,H;bool flying;
    {std::lock_guard g(ed.lock);flying=ed.free;to_=ed.goal;if(!liveCam) liveEye=ed.cam;if(ed.spin) to_.ang=liveEye.ang;mid=freeMiddle(layout());W=ed.W;H=ed.H;}
    if(flying) {flyStep(o,dt);return;}
    static View3 off;static float part=0;const bool back_=freeOn;freeOn=false; // after a flight it glides back
    if(!beside) {liveOff();return;}
    const float k=1-std::exp(-dt*9);auto go=[&](float& a,float b){a+=(b-a)*k;};
    if(std::fabs(to_.ang-liveEye.ang)>3.1416f) liveEye.ang=to_.ang-std::remainder(to_.ang-liveEye.ang,6.2831853f);
    go(liveEye.ang,to_.ang);go(liveEye.tilt,to_.tilt);go(liveEye.zoom,to_.zoom);for(int i=0;i<3;i++) go(liveEye.at[i],to_.at[i]);
    View3 v=lookAt(liveEye,mid,W,H,o.at,o.heading,o.arm,o.arms);
    if(back_ && liveCam) {part=1;off={lastView.from-v.from,lastView.pitch-v.pitch,std::remainder(lastView.yaw-v.yaw,6.2831853f),lastView.lens-v.lens};}
    if(!liveCam) part=0;
    if(part>.001f) {part*=std::exp(-dt*6);v.from=v.from+off.from*part;v.pitch+=off.pitch*part;v.yaw+=off.yaw*part;v.lens+=off.lens*part;}
    aim(v,o.arms);
}

// --- new pictures while the game runs ---
// The game's list of textures is read once, at its start. So the tool (add.py) also makes a few spare ones, each full of numbers that can be told
// from anything else; vise-textures keeps them in memory until the game asks. A new picture is put into one that nobody has asked for yet.
constexpr size_t inkBytes=1441792, inkHead=512;
constexpr Q spareMark=0x5441545F00000000;                      // word j of spare n: mark + n*2^40 + j
struct Spare { Q key; std::vector<Q> at; bool used; };
std::vector<Spare> spares;
bool sparesLooked{};
void findSpares() {
    spares.clear();sparesLooked=true;
    std::vector<uint8_t> t;if(!readFile(shelfDir+L"free.txt",t,1<<16)) return;
    t.push_back(0);for(char *e{},*c=strtok_s(reinterpret_cast<char*>(t.data()),"\r\n",&e);c;c=strtok_s(nullptr,"\r\n",&e)) if(const Q k=strtoull(c,nullptr,16)) spares.push_back({k,{},false});
    constexpr size_t step=1<<20;std::vector<Q> b(step/8);MEMORY_BASIC_INFORMATION m;int found=0;
    for(Q a=0x10000;a<0x7FFF00000000 && VirtualQuery(reinterpret_cast<void*>(a),&m,sizeof m);a=Q(m.BaseAddress)+m.RegionSize) {
        if(m.State!=MEM_COMMIT || m.Type!=MEM_PRIVATE || m.Protect!=PAGE_READWRITE || m.RegionSize<inkBytes) continue;
        const Q start=Q(m.BaseAddress),end=start+m.RegionSize;
        for(Q p=start;p+8<=end;p+=step) {
            const size_t n=size_t(std::min<Q>(step,end-p))/8;SIZE_T got{};
            if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),b.data(),n*8,&got) || got!=n*8) continue;
            for(size_t i=0;i<n;i++) {
                const Q o=b[i]-spareMark;if(o>>40>=spares.size() || (o&0xFFFFFFFFFF)) continue;
                const Q q=p+i*8;if(q+inkBytes>end) continue;
                std::vector<Q> all(inkBytes/8);bool ok=ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(q),all.data(),inkBytes,&got) && got==inkBytes;
                for(size_t j=0;ok && j<all.size();j++) ok=all[j]==b[i]+j;
                if(ok) {spares[size_t(o>>40)].at.push_back(q);found++;}
            }
        }
    }
    char l[120];sprintf_s(l,"%zu spare places for new pictures, %d found in memory",spares.size(),found);note(l);
}
bool intoSpare(Q key) { // the game can show this one from now on
    std::vector<uint8_t> t;char name[80]{};
    if(readFile(shelfDir+L"files.txt",t,1<<20)) {t.push_back(0);char k[24];sprintf_s(k,"%016llX\t",key);if(const char* c=strstr(reinterpret_cast<char*>(t.data()),k)) strncpy_s(name,c+17,std::min<size_t>(79,strcspn(c+17,"\r\n")));}
    if(!*name || strpbrk(name,"\\/:")) return false;
    if(!readFile(shelfDir+std::wstring(name,name+strlen(name))+L".dgtex",t,inkHead+inkBytes) || t.size()!=inkHead+inkBytes || memcmp(t.data(),"DGTX",4)) return false;
    if(!sparesLooked) findSpares();
    for(Spare& s:spares) if(!s.used && !s.at.empty()) {
        s.used=true;bool ok=true;
        for(Q a:s.at) {
            SIZE_T got{};Q first_=0;                           // still the spare one?
            ok&=ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(a),&first_,8,&got) && first_==spareMark+(Q(&s-spares.data())<<40) && WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(a),t.data()+inkHead,inkBytes,&got) && got==inkBytes;
        }
        if(ok) {std::lock_guard g(spareLock);spareOf.push_back({key,s.key});return true;}
    }
    return false;
}
std::wstring drop_;                                           // the folder the user puts pictures into; set by the test, else found
bool onDisk(const std::wstring& p) {return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES;}
bool hasTool(const std::wstring& dir) {return onDisk(dir+L"_tool\\add\\add.exe") || onDisk(dir+L"_tool\\add.py");}
bool toolRun(const std::wstring& dir,const std::atomic<bool>& stop) { // add.py without a window; true when it came to its end
    wchar_t local[MAX_PATH]{},cmd[1200];GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
    std::wstring py=std::wstring(local)+L"\\Programs\\Python\\Python312\\python.exe";if(GetFileAttributesW(py.c_str())==INVALID_FILE_ATTRIBUTES) py=L"python";
    swprintf_s(cmd,L"\"%s\" -X utf8 \"%s_tool\\add.py\" %s",py.c_str(),dir.c_str(),offline?L"menu":L"live");
    if(const std::wstring e=dir+L"_tool\\add\\add.exe";onDisk(e)) swprintf_s(cmd,L"\"%s\" %s",e.c_str(),offline?L"menu":L"live"); // the public version brings its own Python
    STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
    if(!CreateProcessW(nullptr,cmd,nullptr,nullptr,FALSE,CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,nullptr,nullptr,&si,&pi)) return false;
    DWORD r=WAIT_TIMEOUT;for(int i=0;i<6000 && r==WAIT_TIMEOUT && !stop;i++) r=WaitForSingleObject(pi.hProcess,100); // ten minutes at most; it ends by itself
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return r==WAIT_OBJECT_0;
}
bool (*tool)(const std::wstring&,const std::atomic<bool>&)=toolRun;
Q changedAt(const WIN32_FIND_DATAW& f) {auto q=[](FILETIME t){return Q(t.dwHighDateTime)<<32|t.dwLowDateTime;};return std::max(q(f.ftCreationTime),q(f.ftLastWriteTime));}
Q newest() { // the time of the latest picture that is wholly there; 0: one is still being copied
    static const wchar_t* const in[]={L"Без места",L"Без места (как есть)",L"Спина",L"Перед",L"Руки",L"Ноги сзади",L"Ноги спереди",L"Всё тело",
                                      L"Any place",L"Any place (as is)",L"Back",L"Front",L"Arms",L"Legs back",L"Legs front",L"Whole body"};Q best=1;
    for(auto n:in) {
        WIN32_FIND_DATAW f;WIN32_FILE_ATTRIBUTE_DATA own_;
        if(GetFileAttributesExW((drop_+n).c_str(),GetFileExInfoStandard,&own_)) best=std::max(best,Q(own_.ftLastWriteTime.dwHighDateTime)<<32|own_.ftLastWriteTime.dwLowDateTime); // one moved within the disk keeps its times
        HANDLE h=FindFirstFileW((drop_+n+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE) continue;
        do {
            const wchar_t* e=wcsrchr(f.cFileName,L'.');bool kind=false;for(auto k:{L".png",L".webp",L".jpg",L".jpeg",L".bmp"}) kind|=e && !_wcsicmp(e,k);
            if(!kind) continue;
            const Q at_=changedAt(f);best=std::max(best,at_);
            FILETIME t;GetSystemTimeAsFileTime(&t);const Q now=Q(t.dwHighDateTime)<<32|t.dwLowDateTime;
            HANDLE o=CreateFileW((drop_+n+L"\\"+f.cFileName).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
            if(o==INVALID_HANDLE_VALUE || now<at_+15000000) {if(o!=INVALID_HANDLE_VALUE) CloseHandle(o);FindClose(h);return 0;}
            CloseHandle(o);
        } while(FindNextFileW(h,&f));
        FindClose(h);
    }
    return best;
}
std::atomic<bool> feedEnd{};
Q fedAt{};                                                    // pictures up to this time were dealt with
void feedOnce() {
    WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((shelfDir+L"list.txt").c_str(),&f);if(h==INVALID_HANDLE_VALUE) return;
    FindClose(h);
    const Q last=newest();if(!last || last<=std::max(fedAt,changedAt(f))) return;
    note("new pictures in the folder, the tool prepares them");
    {std::lock_guard g(ed.lock);ed.hint=tr("Готовлю новые картинки...","Preparing new pictures...");}
    const bool done=tool(drop_,feedEnd);fedAt=last;if(feedEnd) return;
    std::vector<Picture> more;int late=0;
    if(done) eachRow([&](char* s){
        Picture p;const Q k=strtoull(s,nullptr,16);if(!k || find(k) || pictures.size()+more.size()>=mostPictures || !readRow(s,p)) return;
        if(offline || intoSpare(k)) {p.fresh=true;more.push_back(std::move(p));} else late++;
    });
    std::lock_guard g(ed.lock);const size_t n=more.size();
    for(auto& p:more) pictures.push_back(std::move(p));
    if(n) {arrange();ed.top=0;ed.thumbs=ed.dirty=true;}
    ed.hint=!done?tr("Новые картинки не обработались: запусти «Добавить в игру»","The new pictures failed: run \"Add to game\""):late?tr("Часть новых картинок появится после перезапуска игры","Some new pictures come after a restart of the game"):n?tr("Новые картинки добавлены, они первые","New pictures added, they come first"):"";
    char t[120];sprintf_s(t,"%zu new pictures added, %d wait for the next start%s",n,late,done?"":"; the tool failed");note(t,done?VISE_LOG_INFO:VISE_LOG_WARN);
}
std::thread feeder;
void feed() {
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    if(drop_.empty()) for(auto up:{L"..\\Skindicate\\",L"..\\..\\..\\..\\Мои тату\\",L"..\\..\\Мои тату\\",L"Мои тату\\"}) if(drop_.empty() && hasTool(own(up))) drop_=own(up);
    if(drop_.empty()) {note("no folder for new pictures",VISE_LOG_WARN);return;}
    while(!feedEnd) {feedOnce();for(int i=0;i<20 && !feedEnd;i++) Sleep(100);}
}

// --- every script tick ---
// What the hands and the camera do; the keys that open other menus stay the game's.
constexpr U blocked[]={0x07CE1E61,0xF84FA74F,0xB2F377E8,0xE30CD707,0xDE794E3E,0xDB096B85,0x9469BE68,0xCEE12B50,0xD0842EDF,0xF78D7337,0x7F8D09B8,0x9959A6F0,0xF8982F00,0x889A626F,
                       0xAC4BD4F1,0xB73BCA77,0xF19BE385,0xCEFD9220,0x4CF871D0};
constexpr U turning[]={0xA987235F,0xD2047988};                // look left/right and up/down
void block() {
    auto off=[](U a){vise_native_ctx_v1 c{};c.size=sizeof c;c.args[1]=a;c.arg_count=3;api->invoke_native(api->ctx,nBlock,&c);};
    for(U a:blocked) off(a);
    if(!camera) for(U a:turning) off(a);
}
std::atomic<int> state{};                                     // 0 not looked, 1 looking, 2 looked, 3 in use, 4 given up
std::atomic<int> usable{};
std::thread finder;
Q nextLook{}, polled{};
int looks{};
bool loaded{}, shops{};
void remember() {if(past.empty() || past.back()!=want) past.push_back(want);if(past.size()>50) past.erase(past.begin());}
bool changes(Q now,bool& save) { // takes what was done in the menu over into the list; true: something is new
    bool go=applyAsked.exchange(false),none=false;save=saveAsked.exchange(false);int undo=undoAsked.exchange(0);
    {
        std::lock_guard g(ed.lock);
        if(ed.wheelAt && now-ed.wheelAt>=400 && !ed.drag) go=true;
        if(undo) {
            for(;undo && !none;undo--) {
                if(ed.list!=want) ed.list=want;           // sized or moved, not applied yet
                else if(past.empty()) none=true;
                else {want=ed.list=past.back();past.pop_back();go=true;}
            }
            ed.sel=-1;ed.slide=ed.drag=ed.pulled=ed.moved=false;ed.dirty=true;ed.wheelAt=0;if(none) ed.hint=tr("Отменять больше нечего","Nothing more to undo");
        } else if((go || save) && ed.list!=want) remember();
        if(go || save) {ed.wheelAt=0;want=saved=ed.list;}
    }
    return go;
}
void allOff(Q now) {
    if(open_ && edited==me) open_=false;
    {std::lock_guard g(ed.lock);remember();}
    want.clear();saved.clear();unknown.clear();keep();note(apply(now)?"all taken off":"the look is not loaded; they come off when it is");
}
// The saved ones go on by themselves once the look has settled, and again when a loaded save brings another look.
void settle(Q now) {
    if(again) return;
    if(!readLook(now_)) {steady=0;return;}
    if(started && now_.handle!=seen.handle) started=false;    // another save
    if(started) bought();
    if(!steady || now_.handle!=seen.handle || now_.n!=seen.n || memcmp(now_.part,seen.part,now_.n*4)) {memcpy(&seen,&now_,offsetof(Look,part)+now_.n*4);steady=now;return;}
    if(now-steady<3000) return;
    if(started && agrees(now_)) {calm=true;if(now-redone>120000) tries=0;return;}
    if(started && (now-redone<10000 || tries>=5)) return;     // something else keeps changing the look: leave it
    if(started && ++tries==5) note("the look keeps losing the tattoos, no more tries for now",VISE_LOG_WARN);
    if(!started && !held()) on.clear();                       // the load brought the game's own back: other places
    if(!started) {
        int left=0;for(U u:ours) if(now_.has(u)) {bool used=false;for(int i=0;i<slotCount;i++) used|=stock[i].item==u && inUse(i);left+=!used;}
        if(left) {char t[120];sprintf_s(t,"%d tattoos borrowed earlier were still in the save on %s: taken off",left,names_[me]);note(t);}
        veilTill=now+veilFor;
    }
    started=true;redone=now;apply(now);
}
void VISE_CALL tick(void*,double) {
    const Q now=GetTickCount64();
    if(liveCam && (!open_ || nobody())) liveOff();
    if(reword.exchange(false)) {unmount();nextMenu=0;}
    mount(now);
    if(!state && now>=nextLook) {
        if(finder.joinable()) finder.join();
        state=1;finder=std::thread([]{if(!loaded) {load();loaded=true;}usable=search();state=2;});
    }
    if(state==2) {
        int open=0;for(int i=0;i<slotCount;i++) open+=slots[i].ready() && whole(i);
        char t[120];sprintf_s(t,"%d of %d places to borrow found, %d without a frame%s",usable.load(),slotCount,open,lines?"":", the lines are elsewhere");
        const bool all=usable*4>=slotCount*3;
        if(all || (++looks>=30 && usable)) {note(t);loadWorn();for(int i:{1,0}) {as(i);want=saved;early();}veil();state=3;if(!feeder.joinable() && !views.empty()) feeder=std::thread(feed);}
        else {nextLook=now+10000;state=looks<30?0:4;if(looks==1 || state==4) note(t,VISE_LOG_WARN);}
    }
    if(state==3) {
        if(open_ && now-drawnAt<1500) {as(edited);liveStep();}
        bool wait=false;
        for(int i:{1,0}) {
            as(i);if(!rest.dressSet) dress(now);              // one at a time
            if(again) {if(now>=again && (now>=again+6000 || !stillOn())) {finish(now);steady=now;} else wait=true;}
        }
        if(wait) {if(open_) block();return;}                  // before the presses are read: none gets lost
    }
    int32_t up{};const bool menuOpen=api->is_menu_open && api->is_menu_open(api->ctx,&up)==VISE_OK && up;
    const bool tap=tapped((GetAsyncKeyState(int(hotkey))&0x8000)!=0,inFront() && !menuOpen,now);
    const int edit=asked[EDIT].exchange(0)+tap,off=state==3?asked[OFF].exchange(0):0;           // asked too early: done later
    if(state!=3) {if(edit) note("not ready yet, or no places to borrow were found",VISE_LOG_WARN);return;}
    if(!shops) shops=readShops();
    if(placed.exchange(false)) keep();
    for(int i:{1,0}) if(gone[i].exchange(0)) {as(i);allOff(now);}
    as(open_?edited:off || edit?played():0);                  // the one played
    if(off) allOff(now);
    if(edit) {if(!hudId.id || views.empty() || bodies[0].t.empty()) note("the editor needs the overlay, views.bin and body.bin",VISE_LOG_WARN);else openEditor(now);}
    if(open_) {
        block();menuUp=menuOpen;
        bool save;const bool go=changes(now,save);
        if(save) open_=false;                                 // the threads end by themselves
        if(go || save) {
            const bool ok=apply(now);
            if(!ok) keep();
            std::lock_guard g(ed.lock);ed.hint=ok?shortage:me?tr("Джейсон ещё не загружен, тату появятся позже","Jason is not loaded yet, the tattoos come later"):tr("Люсия ещё не загружена, тату появятся позже","Lucia is not loaded yet, the tattoos come later");
            tries=0;
        }
        return;
    }
    if(now-polled<250) return;
    const bool load=nobody();
    if(load || (polled && now-polled>3000)) for(int i:{1,0}) {as(i);started=false;steady=0;tries=0;} // a save is, or may have been, loaded
    polled=now;
    if(load) {veil();return;}
    for(int i:{1,0}) {as(i);settle(now);}
    unveil(now);
}
} // namespace mine

VISE_PLUGIN_ENTRY(const vise_host_api_v1* h,vise_plugin_info_v1* info) {
    using namespace mine;
    if(!h || !info || h->abi_major!=1 || h->abi_minor<6 || !h->log || !h->target_image ||
       !h->register_tick || !h->unregister_tick || !h->invoke_native || !h->register_hud || !h->unregister_hud) return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),1,6,{"Skindicate",10},{"1.0.8",5},{"Custom",6}};
    api=h;
    vise_target_image_info_v1 im{};im.size=sizeof im;
    if(h->target_image(h->ctx,&im)!=VISE_OK || !image_is_1021(im)) {
        note("made for game build 1.0.2.1, not loaded",VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    base=im.base_address;
    if(!h->resolve_native_name || h->resolve_native_name(h->ctx,{"VISE::_LOAD_OUTFIT_COLLECTION",29},&loadSet)!=VISE_OK ||
       h->resolve_native_name(h->ctx,{"VISE::_GET_OUTFIT_COLLECTION_ITEM",33},&itemAt)!=VISE_OK) {loadSet=0;note("nobody can be dressed by the mod itself",VISE_LOG_WARN);}
    if(h->register_hud(h->ctx,draw,nullptr,&hudId)!=VISE_OK) {hudId={};note("no overlay, so no editor",VISE_LOG_WARN);}
    h->register_tick(h->ctx,tick,nullptr,&tickId);
    note("1.0.8 ready");
    return VISE_OK;
}
// all_salons calls this when every tattoo is to go, so these do not come back by themselves.
extern "C" __declspec(dllexport) void my_tattoo_take_off() {mine::gone[0]++;}
extern "C" __declspec(dllexport) void my_tattoo_take_off_jason() {mine::gone[1]++;}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* h) {
    using namespace mine;
    closeEditor();liveOff();feedEnd=true;if(feeder.joinable()) feeder.join();
    if(tickId.id) h->unregister_tick(h->ctx,tickId);
    if(hudId.id) h->unregister_hud(h->ctx,hudId);
    tickId=hudId={};
    if(finder.joinable()) finder.join();
    unmount();
    for(int k:{1,0}) {as(k);endDress();for(auto& p:on) for(int i:p.slots) giveBack(i);}
    for(const auto all=veiled;int i:all) giveBack(i);
}
