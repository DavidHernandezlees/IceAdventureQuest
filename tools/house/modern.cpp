// Offline orthographic sprite baker. Units are metres. No game or graphics dependencies.
// Compile with C++17 and optimizations, then run bake_modern.py with the executable path.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>
#include <random>
using namespace std;
struct V {
    double x,y,z;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(double t)const{return {x*t,y*t,z*t};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    V unit()const{return *this*(1/sqrt(max(1.e-18,dot(*this))));}
};
V absolute(V a){return {abs(a.x),abs(a.y),abs(a.z)};}
V positive(V a){return {max(0.,a.x),max(0.,a.y),max(0.,a.z)};}
V divv(V a,V b){return {a.x/b.x,a.y/b.y,a.z/b.z};}
V color(int c){return {double(c>>16),double((c>>8)&255),double(c&255)};}
constexpr double pi=3.14159265359;
enum Shape {Block,Oval,Drum};
struct Part {
    Shape kind;
    V center,half;
    int paint;
    double bevel;
    double distance(V q)const {
        if(kind==Oval) {
            auto p=divv(q,half);
            return (sqrt(p.dot(p))-1)*min({half.x,half.y,half.z});
        }
        V a=absolute(q)-half+V{bevel,bevel,bevel};
        if(kind==Drum) {
            double r=min(half.x,half.y);
            auto p=divv(q,half);
            a.x=(sqrt(p.x*p.x+p.y*p.y)-1)*r+bevel;a.y=-r;
        }
        auto b=positive(a);
        return sqrt(b.dot(b))+min(0.,max({a.x,a.y,a.z}))-bevel;
    }
    bool hit(V o,V d,V inv,double &t)const {
        V q=o-center;
        V p={-q.x*inv.x,-q.y*inv.y,-q.z*inv.z};
        V r=absolute({half.x*inv.x,half.y*inv.y,half.z*inv.z});
        double start=max({0.,p.x-r.x,p.y-r.y,p.z-r.z});
        double end=min({t,p.x+r.x,p.y+r.y,p.z+r.z});
        if(start>end)return false;
        if(kind==Oval) {
            V a=divv(q,half),b=divv(d,half);
            double A=b.dot(b),B=a.dot(b),D=B*B-A*(a.dot(a)-1);
            if(D<0)return false;
            double k=(-B-sqrt(D))/A;
            if(k<0||k>=t)return false;
            t=k;return true;
        }
        for(int n=0;n<45&&start<=end+.00001;++n) {
            double step=distance(q+d*start);
            if(step<.00012){t=start;return true;}
            start+=step;
        }
        return false;
    }
    V normal(V at)const {
        V q=at-center;
        if(kind==Oval)return divv(divv(q,half),half).unit();
        V a{.0001,0,0},b{0,.0001,0},c{0,0,.0001};
        return V{distance(q+a)-distance(q-a),distance(q+b)-distance(q-b),
                 distance(q+c)-distance(q-c)}.unit();
    }
};
struct Model {
    vector<Part> parts;
    void box(double x,double y,double z,double w,double d,double h,int c,double bevel=.012,Shape kind=Block){
        parts.push_back({kind,{x,y,z},{w/2,d/2,h/2},c,min(bevel,.49*min({w,d,h}))});
    }
    void egg(double x,double y,double z,double w,double d,double h,int c){box(x,y,z,w,d,h,c,0,Oval);}
    void cyl(double x,double y,double z,double w,double d,double h,int c,double b=.01){box(x,y,z,w,d,h,c,b,Drum);}
    static constexpr int oak=0xc09063, walnut=0x775039, cream=0xf3eade, linen=0xdfcfb9,
        clay=0xb56848, moss=0x788067, brass=0xc29b59, black=0x302c2b, stone=0xe4d5bf, paper=0xfffbf5;
    void legs(double w,double d,double h,int c=walnut,double r=.06){
        for(int i:{-1,1})for(int j:{-1,1})cyl(i*w/2,j*d/2,h/2,r,r,h,c);
    }
    void vase(double x,double y,double z,double s,int c=cream) {
        egg(x,y,z+.12*s,.21*s,.21*s,.26*s,c);
        cyl(x,y,z+.24*s,.105*s,.105*s,.12*s,c);
        cyl(x,y,z+.30*s,.067*s,.067*s,.004*s,walnut);
    }
    void stack(double x,double y,double z) {
        for (int i=0;i<3;++i)
            box(x+(i%2)*.025,y,z+.02+i*.041,.28,.19,.04,i==0?moss:i==1?paper:clay,.004);
    }
    void shelf(double w,double d,double h,int count,int c=oak){
        box(0,0,.07,w-.11,d-.08,.14,walnut);
        box(0,0,h/2+.03,w,d-.05,h-.06,c);
        for(int i=0;i<count;++i){
            double x=w*((i+.5)/count-.5);
            box(x,-d/2+.024,h/2+.05,w/count-.012,.047,h-.13,c,.006);
            box(x,-d/2-.01,h-.11,.13,.025,.016,brass);
        }
    }
    void tap(double x,double y,double z){
        cyl(x,y,z+.16,.036,.036,.32,brass);
        box(x,y-.086,z+.315,.036,.20,.036,brass);
        cyl(x,y-.172,z+.29,.035,.035,.07,brass);
    }
    void glow(double x,double y,double h){
        cyl(x,y,h+.04,.25,.25,.08,walnut);
        cyl(x,y,h+.18,.045,.045,.34,brass);
        egg(x,y,h+.39,.32,.32,.32,0xffe6a4);
    }
    void pillow(double x,double y,double z,int c){
        box(x,y,z,.42,.235,.425,c,.11);
        egg(x,y-.06,z,.38,.15,.39,c);
    }
    Model(int k) {
        switch(k){
        case 0: case 1: { // Modular sofa and reading chair
            const double w=k==0?2.55:1.09;int c=k==0?cream:moss;
            box(0,0,.105,w-.18,.83,.18,walnut,.07);
            box(0,0,.24,w,1.04,.30,c,.142);
            box(0,.36,.56,w,.34,.77,c,.165);
            for(int i:{-1,1}){
                box(i*(w/2-.124),-.039,.43,.25,.95,.55,c,.12);
                if(!k)pillow(i*.79,.01,.71,i>0?clay:moss);
            }
            int n=k?1:3;
            for(int j=0;j<n;j++){
                double u=(w-.435)/n;
                box((j-(n-1)*.5)*u,-.143,.405,u-.008,.753,.24,c,.108);
                box((j-(n-1)*.5)*u,.218,.72,u-.008,.255,.52,c,.115);
            }
            if(!k)pillow(-.44,-.052,.68,0xc1966b);
            break;}
        case 2: // Woven rug
            box(0,0,.012,2.69,1.85,.024,0xbea586);
            box(0,0,.026,2.61,1.77,.008,linen);
            box(0,0,.031,2.38,1.55,.004,0xcab598);
            box(0,0,.034,2.35,1.52,.004,0xe6d7c3);
            for(int i:{-1,1})for(int j=-27;j<=27;j++)
                box(i*1.36,j*.033,.01,.065,.017,.015,cream);
            break;
        case 3:
            cyl(0,0,.2,.88,.51,.39,walnut,.045);
            cyl(0,0,.415,1.43,.86,.097,stone,.036);
            stack(-.28,0,.465);vase(.3,.012,.465,.86,clay);break;
        case 4:
            cyl(0,0,.044,.46,.46,.088,stone);
            cyl(0,0,.87,.038,.038,1.67,brass);
            cyl(0,0,1.59,.56,.56,.34,0xffe6a4,.028);
            cyl(0,0,1.76,.47,.47,.014,cream);break;
        case 5: { // Olive tree
            cyl(0,0,.26,.55,.55,.52,0xb59e83,.062);
            cyl(0,0,.52,.48,.48,.018,0x4e3828);
            cyl(0,0,.91,.062,.062,1.06,walnut);
            mt19937 rng(91);
            for(int i=0;i<74;i++){
                double a=i*2.4,r=.09+(rng()%240)/1000.,z=1.04+(rng()%800)/1000.;
                if(z>1.58)r*=.66;
                int colors[]={0x647943,0x879652,0x495b39,0x75905a,0x446141};
                egg(r*cos(a),r*sin(a),z,.19,.175,.31,colors[i%5]);
            }break;}
        case 6:
            box(0,0,.12,1.72,1.98,.22,walnut);
            box(0,0,.275,1.95,2.18,.29,linen,.115);
            box(0,1,.62,1.97,.20,1.24,0xb2997f,.098);
            box(0,0,.507,1.9,2,.235,paper,.109);
            box(0,-.307,.616,1.994,1.52,.238,cream,.112);
            box(0,.32,.74,1.98,.24,.115,linen,.055);
            for(int i:{-1,1}) {
                box(i*.45,.693,.72,.84,.42,.25,paper,.116);
                box(i*.354,.53,.809,.67,.306,.26,linen,.126);
            }
            box(0,-.644,.764,2.04,.53,.085,moss,.042);
            for(int i:{-1,1})box(i*.993,-.644,.59,.073,.53,.39,moss,.035);
            break;
        case 7:shelf(.62,.48,.54,1);glow(0,0,.54);break;
        case 8:
            shelf(1.72,.62,2.10,4);
            for(double x:{-.47,-.39,.39,.47})box(x,-.328,1.1,.021,.04,.54,black);
            break;
        case 9:
            shelf(1.84,.49,.79,3,walnut);vase(-.55,0,.79,1.6,linen);
            vase(-.28,0,.79,.95,clay);stack(.48,0,.79);break;
        case 10:
            shelf(2.32,.53,.49,4,oak);
            box(0,0,.567,.67,.24,.095,black);
            box(0,0,1.147,1.96,.092,1.105,black);
            box(0,-.049,1.147,1.91,.016,1.05,0x354043);break;
        case 11:
            shelf(2.21,.88,.91,4,moss);
            box(0,0,.95,2.38,1.03,.102,stone,.035);
            cyl(-.48,0,1.046,.39,.39,.11,walnut,.044);
            for(int i=0;i<5;i++)egg(-.48+.11*cos(i*1.25),.11*sin(i*1.25),1.117,.13,.13,.123,i%2?clay:0xe7bc63);
            vase(.68,0,1.,1.12);break;
        case 12:
            shelf(2.24,.73,.89,4,oak);
            box(0,0,.93,2.29,.77,.085,stone);
            box(0,-.367,.509,.88,.059,.65,black);
            box(0,-.401,.47,.73,.02,.41,0x4d5554);
            box(0,-.429,.73,.77,.048,.038,brass);
            box(0,0,.98,.91,.59,.025,black);
            for(int i:{-1,1})for(int j:{-1,1})cyl(i*.219,j*.14,1.,.203,.203,.016,0x676662);
            box(0,.292,1.84,.49,.16,.67,0x9f998d);
            box(0,.114,1.589,1.097,.525,.165,cream);
            vase(.855,.11,.974,1,moss);break;
        case 13:
            shelf(1.91,.715,.901,3,oak);
            box(0,0,.945,1.95,.76,.089,stone);
            box(0,-.03,.996,.809,.47,.015,0xaba99b);
            box(0,-.03,1.006,.742,.423,.01,0x6c756f);
            tap(0,.27,.995);vase(.706,0,.99,.825,walnut);break;
        case 14:
            box(0,0,1.,.97,.75,2.,0x625f58,.046);
            for(int i:{-1,1}){
                box(i*.242,-.35,1.32,.477,.1,1.35,0xb7b9b4,.033);
                box(i*.061,-.425,1.2,.032,.067,.67,black);
            }
            box(0,-.35,.32,.965,.114,.607,0xadaea9,.03);break;
        case 15:
            cyl(0,0,.325,1.88,.902,.65,paper,.17);
            cyl(0,0,.621,1.91,.955,.139,cream,.061);
            cyl(0,0,.679,1.70,.77,.033,0xabc7c3);
            cyl(0,0,.695,1.62,.69,.006,0xcbe1db);
            tap(.52,.339,.658);break;
        case 16:
            shelf(1.58,.61,.82,3);
            box(0,0,.862,1.62,.65,.09,stone);
            cyl(0,-.041,.951,.63,.413,.137,paper,.056);
            cyl(0,-.041,1.019,.513,.314,.009,0xcacac3);
            tap(0,.212,.91);
            box(0,.258,1.642,.905,.07,.897,brass,.035);
            box(0,.22,1.642,.855,.015,.845,0xc2d4d6);
            vase(.59,0,.91,.83,moss);break;
        case 17:
            cyl(0,-.095,.22,.416,.549,.44,paper,.092);
            cyl(0,-.095,.47,.466,.607,.084,cream,.031);
            box(0,.277,.512,.471,.20,.82,paper,.089);
            cyl(0,.28,.927,.106,.067,.01,brass);break;
        case 18:
            for(int i:{-1,1})cyl(i*.58,0,.35,.387,.50,.71,walnut,.035);
            cyl(0,0,.746,2.17,1.069,.106,oak,.039);
            for(int i:{-1,1})for(int j:{-1,1}) {
                cyl(i*.473,j*.322,.808,.32,.32,.021,cream);
                cyl(i*.473,j*.322,.825,.247,.247,.019,paper);
            }
            vase(0,0,.8,1.18,moss);break;
        case 19:
            legs(.4,.4,.473);cyl(0,0,.479,.565,.56,.132,linen,.043);
            for(int i:{-1,1})cyl(i*.195,.175,.639,.046,.046,.579,walnut);
            box(0,.199,.825,.55,.154,.221,oak,.075);break;
        case 20:
            box(0,.176,1.031,1.60,.052,2.06,walnut);
            for(int i:{-1,1})box(i*.775,0,1.036,.055,.411,2.07,oak);
            for(int i=0;i<6;i++){
                box(0,0,.052+.40*i,1.60,.425,.052,oak);
                if(i==5)break;
                for(int j=0;j<9;j++){
                    double h=.201+.034*((j*7+i)%5);
                    int colors[]={cream,moss,linen,clay,black,0xbda882};
                    box(-.692+.078*j+(i%2)*.77,-.017,.08+.4*i+h/2,.074,.283,h,colors[(j+i)%6],.004);
                }
                vase((i%2?-.4:.36),0,.081+.4*i,1.,i%2?linen:moss);
            }break;
        case 21:
            legs(1.65,.65,.748,black,.055);
            box(0,0,.751,1.82,.798,.097,walnut);
            box(0,.128,.845,.34,.18,.09,black);
            box(0,.129,1.137,.893,.067,.487,black);
            box(0,.092,1.137,.852,.01,.441,0x596862);
            box(0,-.205,.822,.518,.181,.029,0x444846);
            stack(.635,.06,.8);break;
        case 22:
            box(0,0,.53,1.63,.082,1.06,walnut);
            box(0,-.043,.53,1.57,.013,1.,cream);
            box(0,-.057,.397,1.38,.015,.168,moss);
            egg(-.28,-.059,.576,.54,.017,.54,clay);
            box(.366,-.063,.634,.247,.012,.422,0xc9a579);
            box(0,-.072,.231,1.38,.014,.173,0xb99c82);break;
        case 23:
            box(0,0,.616,2.10,.538,1.229,stone,.029);
            box(0,-.262,.526,1.63,.061,.739,black);
            for(int i=-9;i<=9;i++){
                double h=.102+.08*(cos(i*4.)+.98);
                egg(i*.079,-.299,.236+h/2,.112,.041,h,clay);
                egg(i*.079,-.318,.211+h*.35,.081,.022,h*.71,0xffbd52);
            }
            box(0,0,1.235,2.186,.609,.08,oak);
            vase(.72,0,1.28,1.31,moss);stack(-.67,0,1.279);break;
        }
    }
};

V inverse(V d){return divv({1,1,1},d+V{1.e-12,1.e-12,1.e-12});}
V shade(const Model &m,const Part &part,V q,V eye,double jitter) {
    V n=part.normal(q);
    V light=V{-.49,-.55,1.03}.unit();
    // Ambient contact and a broad, stratified key light.
    double occ=0;
    for(double dist:{.026,.092,.23}){
        V at=q+n*dist;
        double a=min(dist,at.z+.025);
        for(auto &p:m.parts)if(&p!=&part)a=min(a,p.distance(at-p.center));
        occ+=clamp(1-a/dist,0.,1.);
    }
    double sun=0;
    for(int i=0;i<5;i++){
        double theta=i*2.39996+jitter;
        V dir=(light+V{cos(theta),sin(theta),0}*(.205*sqrt(i+.25))).unit();
        auto inv=inverse(dir);
        double t=8;
        if(n.dot(dir)<=0)continue;
        for(auto &p:m.parts)if(&p!=&part && p.hit(q+n*.002,dir,inv,t))break;
        sun+=max(0.,n.dot(dir))*(t<8?.017:.2);
    }
    double f=(.82+.131*n.z+.206*sun+.032*(n.y-n.x))*(1-.126*occ);
    if(part.paint==Model::oak||part.paint==Model::walnut){
        f+=.03*sin(298*(q.y+q.z)+.82*sin(6*q.x))+.014*cos(712*q.z+7*q.x);
    }
    if(part.paint==Model::stone)f+=.034*cos(39*q.x+24*q.y+3*sin(q.x*17+q.y*4));
    if(part.paint==0xffe6a4)f=1.01;
    double gloss=pow(max(0.,n.dot((eye+light).unit())),18);
    double g=gloss*(part.paint==Model::brass?47:11)+2.8*jitter-8;
    return color(part.paint)*f+V{g,g,g};
}
void render(int id,int view){
    int dx[]={1,0,-1,1,-1},dy[]={-1,0,1,1,-1};
    double x=dx[view],y=dy[view];
    V eye=V{x,y,1}.unit(),right=view==1?V{1,0,0}:V{-y,x,0}.unit();
    V up=view==1?V{0,1,0}:V{-x,-y,2}.unit();
    V d=eye*(-1),inv=inverse(d);
    Model m(id);
    mt19937 rng(31);
    vector<unsigned char> pixels;
    for(int j=0;j<320;j++)for(int i=0;i<320;i++){
        V c{};int hits=0;
        for(int u=0;u<2;u++)for(int v=0;v<2;v++){
            V o=eye*5+right*((i+.25+u*.5-160)*.0105)+up*((160-j-.25-v*.5)*.0105+(view==1?0:.6));
            const Part *best=nullptr;
            double t=10;
            for(auto &p:m.parts)if(p.hit(o,d,inv,t))best=&p;
            if(!best)continue;
            c=c+shade(m,*best,o+d*t,eye,(rng()%628)*.01);
            hits++;
        }
        for(double value:{c.x,c.y,c.z})pixels.push_back((unsigned char)clamp(value/max(1,hits)+.5,0.,255.));
        pixels.push_back((unsigned char)((hits*255+2)/4));
    }
    char path[48];snprintf(path,sizeof(path),"%02d-%d.rgba",id,view);
    FILE *f=fopen(path,"wb");
    if(!f||fwrite(pixels.data(),1,pixels.size(),f)!=pixels.size())abort();
    fclose(f);
}
int main(){
    atomic<int> next{0};
    vector<thread> workers;
    for(unsigned i=0;i<max(1u,min(12u,thread::hardware_concurrency()));++i)
        workers.emplace_back([&]{for(int n;(n=next++)<120;)render(n/5,n%5);});
    for(auto &worker:workers)worker.join();
}
