// AccessRide Web: سرور C++17 بدون کتابخانه خارجی
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <queue>
#include <random>
#include <algorithm>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <winsock2.h>
#define MSG_NOSIGNAL 0
#else
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define SOCKET int
#define closesocket close
#endif
using namespace std;
using Form = map<string,string>;

struct Passenger { string name; int chair, transfer, noise, vision, hearing, types; double lat=0, lng=0; };
struct Driver { string name, plate; int car, can, approved=0; double lat=0, lng=0; };
struct Trip { string p, d; int status, dest; vector<int> route; };

map<string,Passenger> P; map<string,Driver> D; map<int,Trip> T; int nextTrip=1; mutex mtx;

// ---------- مسیر آرام (داده شلوغی نمایشی است) ----------
struct Node { const char* name; double lat, lng; };
const Node N[] = {{"بیمارستان امام علی",30.8081,56.5456},{"میدان فردوسی",30.8167,56.5594},{"بیمارستان سینا",30.8205,56.5650},{"بازار",30.8096,56.5647},{"میدان بسیج",30.8062,56.5713},{"میدان شهدا",30.8101,56.5781},{"ترمینال",30.8152,56.5779},{"ایستگاه راه‌آهن",30.8125,56.5822},{"دانشگاه زرند",30.8380,56.6226}};
struct Pt { double lat,lng; };
struct Edge { int to; double len,busy; bool against; }; // against: خلاف جهت یک‌طرفه
vector<char> M; vector<Pt> V; vector<vector<Edge>> G; string roads="[", pois="["; string esc(const string& s);
double km(double a,double b,double c,double d){ double y=(c-a)*111, x=(d-b)*96; return sqrt(x*x+y*y); }
string pos(double a,double b){ return "["+to_string(a)+","+to_string(b)+"]"; }
string attr(const string& l,const string& k){ size_t a=l.find(" "+k+"=\""); if(a==string::npos) return ""; a+=k.size()+3; return l.substr(a,l.find('"',a)-a); }
void loadMap(){ // خواندن فایل OpenStreetMap
    ifstream f("map.osm"); string l,type,one,name,amen; Pt cur{}; bool inNode=false;
    auto poi=[&](Pt p){ if(!name.empty()&&!amen.empty()) pois+=(pois.size()>1?",":"")+string("[")+esc(name)+","+esc(amen)+","+to_string(p.lat)+","+to_string(p.lng)+"]"; }; map<string,Pt> all; map<string,int> idx; vector<string> refs;
    while(getline(f,l)){
        if(l.find("<node ")!=string::npos){ cur={atof(attr(l,"lat").c_str()),atof(attr(l,"lon").c_str())}; all[attr(l,"id")]=cur; name=amen=""; inNode=l.find("/>")==string::npos; }
        else if(l.find("</node>")!=string::npos){ poi(cur); inNode=false; }
        else if(l.find("k=\"name\"")!=string::npos) name=attr(l,"v");
        else if(l.find("k=\"amenity\"")!=string::npos||l.find("k=\"shop\"")!=string::npos) amen=attr(l,"v");
        else if(l.find("<way ")!=string::npos){ refs.clear(); type=one=name=amen=""; }
        else if(l.find("<nd ")!=string::npos) refs.push_back(attr(l,"ref"));
        else if(l.find("k=\"highway\"")!=string::npos) type=attr(l,"v");
        else if(l.find("k=\"oneway\"")!=string::npos) one=attr(l,"v");
        else if(l.find("k=\"junction\"")!=string::npos && attr(l,"v")=="roundabout" && one.empty()) one="yes";
        else if(l.find("</way>")!=string::npos){
            if(type.empty()&&!refs.empty()&&all.count(refs[0])) poi(all[refs[0]]);
            if(type.empty()||type=="footway"||type=="path"||type=="steps"||type=="pedestrian"||type=="cycleway"||type=="construction"||type=="proposed") continue;
            double busy = type.rfind("trunk",0)==0||type.rfind("primary",0)==0?3 : type.rfind("secondary",0)==0?2 : type.rfind("tertiary",0)==0?1.5:1;
            string line="["; int prev=-1;
            for(auto& r:refs){ if(!all.count(r)) continue;
                if(!idx.count(r)){ idx[r]=V.size(); V.push_back(all[r]); G.push_back({}); }
                int u=idx[r]; line+=(line.size()>1?",":"")+pos(V[u].lat,V[u].lng);
                if(prev>=0){ double d=km(V[prev].lat,V[prev].lng,V[u].lat,V[u].lng);
                    G[prev].push_back({u,d,busy,one=="-1"}); G[u].push_back({prev,d,busy,one=="yes"}); }
                prev=u; }
            roads+=(roads.size()>1?",":"")+string("{\"n\":")+esc(name)+",\"l\":"+line+"]}";
        }
    }
    roads+="]"; pois+="]";
    vector<int> comp(V.size(),-1); int best=0; size_t bestSize=0;
    for(size_t i=0;i<V.size();i++){ if(comp[i]>=0) continue; vector<int> st={(int)i}; comp[i]=i; size_t n=0;
        while(!st.empty()){ int u=st.back(); st.pop_back(); n++; for(auto& e:G[u]) if(comp[e.to]<0){ comp[e.to]=i; st.push_back(e.to); } }
        if(n>bestSize){ bestSize=n; best=i; } }
    for(int c:comp) M.push_back(c==best);
}
int nearest(double a,double b){ int s=-1; for(size_t i=0;i<V.size();i++) if(M[i] && (s<0 || km(a,b,V[i].lat,V[i].lng)<km(a,b,V[s].lat,V[s].lng))) s=i; return s; }
vector<int> route(int s,int t,bool quiet,bool anyDirection=false){
    vector<double> dist(V.size(),1e9); vector<int> prev(V.size(),-1);
    priority_queue<pair<double,int>> q; dist[s]=0; q.push({0,s});
    while(!q.empty()){ auto [d,u]=q.top(); q.pop(); if(-d>dist[u]) continue;
        for(auto& e:G[u]){ if(e.against&&!anyDirection) continue;
            double w=e.len*(quiet?e.busy:1);
            if(dist[u]+w<dist[e.to]){dist[e.to]=dist[u]+w; prev[e.to]=u; q.push({-dist[e.to],e.to});}}}
    if(dist[t]>=1e9) return anyDirection?vector<int>{}:route(s,t,quiet,true);
    vector<int> r; for(int v=t;v>=0;v=prev[v]) r.push_back(v); reverse(r.begin(),r.end()); return r;
}
// ---------- گزینش راننده: car 0=سواری 1=جادار 2=ون رمپ‌دار 3=ون بالابردار ----------
// بیت‌ها: 1 ویلچر دستی، 2 برقی، 4 عصا، 8 بینایی، 16 شنوایی، 32 حساسیت صدا، 64 ذهنی
bool fits(const Driver& d,const Passenger& p){
    if(!d.approved || (d.can & p.types)!=p.types) return false; // راننده باید همه نیازها را پوشش دهد
    if((p.chair==2 || (p.chair==1 && !p.transfer)) && d.car<2) return false;
    return true;
}
// ---------- ابزارها ----------
string esc(const string& s){ string o="\""; for(char c:s){ if(c=='"'||c=='\\') o+='\\'; if((unsigned char)c>=32) o+=c; } return o+"\""; }
string token(){ static random_device r; string s; for(int i=0;i<24;i++) s+="0123456789abcdef"[r()%16]; return s; }
string decode(const string& s){ string o; for(size_t i=0;i<s.size();i++){
    if(s[i]=='%'&&i+2<s.size()){ o+=char(strtol(s.substr(i+1,2).c_str(),0,16)); i+=2; } else o+=s[i]=='+'?' ':s[i]; } return o; }
int num(Form& f,const string& k){ return atoi(f[k].c_str()); }
string err(const string& m){ return "{\"error\":"+esc(m)+"}"; }

string api(const string& path, Form& f){
    lock_guard<mutex> lock(mtx);
    string id=f["id"];
    // شبیه‌سازی: نقاط تصادفی روی خیابان‌ها و مسیر بین دو نقطه
    auto coord=[&](const string& k){ return atof(f[k].c_str()); };
    if(path=="/api/spots"){
        vector<int> near; for(size_t i=0;i<V.size();i++){ double d=km(coord("lat"),coord("lng"),V[i].lat,V[i].lng); if(M[i]&&d>0.4&&d<3) near.push_back(i); }
        if(near.empty()) for(size_t i=0;i<V.size();i++) if(M[i]) near.push_back(i);
        static mt19937 gen(random_device{}()); shuffle(near.begin(),near.end(),gen);
        string o="["; for(size_t i=0;i<near.size()&&i<6;i++) o+=(o.size()>1?",":"")+pos(V[near[i]].lat,V[near[i]].lng);
        return "{\"spots\":"+o+"]}";
    }
    if(path=="/api/path"){
        auto r=route(nearest(coord("a"),coord("b")),nearest(coord("c"),coord("d")),num(f,"quiet"));
        if(r.empty()) return err("مسیری پیدا نشد");
        double len=0; string o="[";
        for(size_t i=0;i<r.size();i++){ if(i) len+=km(V[r[i-1]].lat,V[r[i-1]].lng,V[r[i]].lat,V[r[i]].lng); o+=(o.size()>1?",":"")+pos(V[r[i]].lat,V[r[i]].lng); }
        return "{\"route\":"+o+"],\"km\":"+to_string(len)+"}";
    }
    if(path=="/api/register"){
        if(f["name"].empty()||f["name"].size()>100) return err("نام را وارد کنید");
        if(P.size()+D.size()>500) return err("ظرفیت نسخه نمایشی پر است");
        string t=token();
        int m=num(f,"types")&127;
        if(!m) return err("حداقل یک نوع معلولیت انتخاب کنید");
        if(f["role"]=="p") P[t]={f["name"],m&2?2:m&1?1:0,num(f,"transfer"),!!(m&32),!!(m&8),!!(m&16),m};
        else D[t]={f["name"],f["plate"],num(f,"car"),m};
        return "{\"id\":"+esc(t)+"}";
    }
    const char* key=getenv("ADMIN_KEY"); if(!key) key="1234";
    if(path=="/api/admin"){
        if(f["key"]!=key) return err("رمز اشتباه است");
        if(D.count(f["driver"])) D[f["driver"]].approved=1;
        string o="["; for(auto& [k,d]:D) if(!d.approved) o+=(o.size()>1?",":"")+string("{\"id\":")+esc(k)+",\"info\":"+esc(d.name+" | "+d.plate+" | car "+to_string(d.car))+"}";
        return "{\"pending\":"+o+"]}";
    }
    bool isP=P.count(id), isD=D.count(id);
    if(!isP&&!isD) return err("دوباره ثبت‌نام کنید");
    if(f.count("lat")){ double a=atof(f["lat"].c_str()), b=atof(f["lng"].c_str());
        if(isP){P[id].lat=a;P[id].lng=b;} else {D[id].lat=a;D[id].lng=b;} }
    auto busy=[&](const string& who){ for(auto& [k,t]:T) if((t.p==who||t.d==who)&&t.status<6) return k; return 0; };
    if(path=="/api/request"){
        string d=f["driver"]; int dest=num(f,"dest");
        if(!isP||!D.count(d)||!fits(D[d],P[id])||busy(id)||busy(d)||dest<0||dest>8||!P[id].lat) return err("درخواست ممکن نیست (مبدا را مشخص کنید)");
        auto r=route(nearest(P[id].lat,P[id].lng),nearest(N[dest].lat,N[dest].lng),P[id].noise);
        if(r.empty()) return err("مسیری در نقشه پیدا نشد");
        T[nextTrip++]={id,d,0,dest,r};
    }
    int tid=busy(id);
    if(path=="/api/act"&&tid){ Trip& t=T[tid];
        if(f["do"]=="cancel"&&t.status<3) t.status=7;
        else if(f["do"]=="next"&&isD&&t.status<6) { t.status++;
            if(t.status==2){ D[t.d].lat=P[t.p].lat; D[t.d].lng=P[t.p].lng; } // شبیه‌سازی حرکت
            if(t.status==6){ P[t.p].lat=D[t.d].lat=N[t.dest].lat; P[t.p].lng=D[t.d].lng=N[t.dest].lng; } }
        tid=busy(id);
    }
    if(tid){ Trip& t=T[tid]; Passenger& p=P[t.p]; Driver& d=D[t.d];
        double len=0; for(size_t i=1;i<t.route.size();i++) len+=km(V[t.route[i-1]].lat,V[t.route[i-1]].lng,V[t.route[i]].lat,V[t.route[i]].lng);
        string r="["; for(int n:t.route) r+=(r.size()>1?",":"")+pos(V[n].lat,V[n].lng);
        return "{\"trip\":{\"status\":"+to_string(t.status)+",\"route\":"+r+"],\"p\":"+pos(p.lat,p.lng)+",\"d\":"+pos(d.lat,d.lng)+
          ",\"driver\":"+esc(d.name+" - "+d.plate)+",\"passenger\":"+esc(p.name)+",\"chair\":"+to_string(p.chair)+",\"noise\":"+to_string(p.noise)+
          ",\"vision\":"+to_string(p.vision)+",\"hearing\":"+to_string(p.hearing)+",\"types\":"+to_string(p.types)+",\"car\":"+to_string(d.car)+",\"km\":"+to_string(len)+"}}";
    }
    if(isP){ vector<pair<pair<int,double>,string>> v; Passenger& p=P[id];
        for(auto& [k,d]:D) if(fits(d,p)&&d.lat&&!busy(k)) v.push_back({{-d.car,p.lat?km(p.lat,p.lng,d.lat,d.lng):0},k});
        sort(v.begin(),v.end()); // اولویت: نوع ماشین، سپس فاصله
        string o="["; for(auto& [s,k]:v) o+=(o.size()>1?",":"")+string("{\"id\":")+esc(k)+",\"name\":"+esc(D[k].name)+",\"car\":"+to_string(D[k].car)+",\"km\":"+to_string(s.second)+"}";
        return "{\"drivers\":"+o+"]}";
    }
    return "{\"approved\":"+to_string(D[id].approved)+"}";
}
void handle(SOCKET c){
    #ifdef _WIN32
    DWORD tv=5000;
#else
    timeval tv{5,0};
#endif
    setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,(const char*)&tv,sizeof tv);
    string req; char buf[4096]; size_t head=string::npos, len=0;
    while(req.size()<16384){ int n=recv(c,buf,sizeof buf,0); if(n<=0) break; req.append(buf,n);
        head=req.find("\r\n\r\n");
        if(head!=string::npos){ size_t h=req.find("Content-Length:"); if(h!=string::npos) len=strtoul(req.c_str()+h+15,0,10);
            if(req.size()>=head+4+len) break; } }
    string method,path; istringstream(req)>>method>>path;
    string body, type="application/json";
    if(method=="POST"&&head!=string::npos){ Form f; istringstream in(req.substr(head+4)); string kv;
        while(getline(in,kv,'&')){ size_t e=kv.find('='); if(e!=string::npos) f[kv.substr(0,e)]=decode(kv.substr(e+1)); }
        body=api(path,f);
    } else if(path=="/roads") body=roads;
    else if(path=="/poi") body=pois;
    else { string file="index.html"; type="text/html";
        if(path=="/leaflet.js"){ file="leaflet.js"; type="application/javascript"; }
        if(path=="/leaflet.css"){ file="leaflet.css"; type="text/css"; }
        ifstream h(file,ios::binary); stringstream s; s<<h.rdbuf(); body=s.str(); }
    string res="HTTP/1.1 200 OK\r\nContent-Type: "+type+"; charset=utf-8\r\nContent-Length: "+to_string(body.size())+"\r\nConnection: close\r\n\r\n"+body;
    for(size_t done=0;done<res.size();){ int n=send(c,res.data()+done,res.size()-done,MSG_NOSIGNAL); if(n<=0) break; done+=n; } closesocket(c);
}
int main(){
#ifdef _WIN32
    WSADATA w; WSAStartup(MAKEWORD(2,2),&w);
#endif
    loadMap(); if(V.empty()){ puts("map.osm not found or empty. Run setup first."); return 1; }
    int port=getenv("PORT")?atoi(getenv("PORT")):8080, yes=1; SOCKET s=socket(AF_INET,SOCK_STREAM,0);
    setsockopt(s,SOL_SOCKET,SO_REUSEADDR,(const char*)&yes,sizeof yes);
    sockaddr_in a{}; a.sin_family=AF_INET; a.sin_port=htons(port); a.sin_addr.s_addr=INADDR_ANY;
    if(::bind(s,(sockaddr*)&a,sizeof a)||listen(s,64)){ puts("Port is busy."); return 1; }
    printf("Open http://localhost:%d\n",port); fflush(stdout);
    while(true){ SOCKET c=accept(s,0,0); thread(handle,c).detach(); }
}
