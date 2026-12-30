// Read back a rectangle of surface evidence, door choices and garden output.
#define ATLAS_TRACE_ACCESS 1
#include "ReachBuild.hpp"
#include <cassert>
#include <cstdio>
using ridge::XY;
using namespace xcgardens;
int main(int argc,char** argv){
    assert(argc==6);
    std::string root=argv[1];
    Land land;assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(root));
    int e=atoi(argv[2]),n=atoi(argv[3]),w=atoi(argv[4]),h=atoi(argv[5]);
    int x=e-502000,y=n-108000;
    int id=(x-reach::west)/600+(y-reach::south)/600*reach::columns;
    reach::Page t;assert(t.load(region,id));
    auto& entry=region.table[id];
    Mesh m;Designer d(t,land,entry,m);
    if(xcfootways::readable(t,entry)&&std::getenv("ATLAS_WALK_TRACE")){
        for(unsigned d=0;d<entry.footways.size;d+=sizeof(xcfootways::Record)){
            xcfootways::Record r;memcpy(&r,entry.footways.data+d,sizeof(r));
            if(r.kind<xcfootways::Foot)continue;
            XY a{t.x+.01f*r.x,t.y+.01f*r.y},b{t.x+.01f*r.u,t.y+.01f*r.v};
            if(std::max(a.x,b.x)<x-3||std::max(a.y,b.y)<y-3||std::min(a.x,b.x)>x+w+3||std::min(a.y,b.y)>y+h+3)continue;
            printf("trail %.2f %.2f %.2f %.2f %.2f\n",a.x+502000.,a.y+108000.,b.x+502000.,b.y+108000.,xcfootways::width(r));
        }
    }
    auto show=[&](int pass){
        printf("E %d N %d to %d,%d pass %d\n",e,n,e+w,n+h,pass);
        for(int j=y+h-1;j>=y;--j){
            printf("%6d ",108000+j);
            for(int i=x;i<x+w;++i){
                XY point{float(i)+.5f,float(j)+.5f};
                if(!d.inside(point,0)){putchar(' ');continue;}
                int k=t.cell(point.x,point.y),use=t.plotKind(k),code=road(t,point);
                int cov=d.cover(point);
                int bit=600*int(point.y-t.y)+int(point.x-t.x);
                bool held=!d.reserved.empty()&&(d.reserved[bit/64]&(uint64_t{1}<<(bit%64)));
                char c=use==10?'P':use==1?'.':use==2?'g':use==9?'Y':use==8?'!':use>=3?'#':' ';
                if(t.pasture[k]&255)c='F';
                if(code)c=code==138?'B':code>=155?'=':code>74?'~':'+';
                if((cov>=64&&cov<128))c='V';
                if(held)c=d.atDrive(point)?'D':'R';
                if(!d.planted.empty()&&(d.planted[bit/64]&(uint64_t{1}<<(bit%64))))c='T';
                if(t.fronts.inWall(-1000,-1000,point.x-t.x,point.y-t.y,0))c='H';
                putchar(c);
            }
            putchar('\n');
        }
    };
    xcstreets::Index idx(entry);
    if(std::getenv("ATLAS_WALK_TRACE"))for(unsigned i=0;i<idx.count;i++){
        xcstreets::Segment s;
        memcpy(&s,idx.bytes+sizeof(s)*i,sizeof(s));
        float ax=t.x+s.ax/32.f,ay=t.y+s.ay/32.f,bx=t.x+s.bx/32.f,by=t.y+s.by/32.f;
        if(std::max(ax,bx)<x-5||std::max(ay,by)<y-5||std::min(ax,bx)>x+w+5||std::min(ay,by)>y+h+5)continue;
        printf("street %u %u %u %.3f %.3f %.3f %.3f %.3f %.4f %.4f %.4f %.4f\n",
            s.key,s.kind,s.flags,ax+502000.,ay+108000.,bx+502000.,by+108000.,
            .001*s.half,.0001*s.lx,.0001*s.ly,.0001*s.rx,.0001*s.ry);
    }
    reach::forHouses(t,land,[&](ridge::House house){
        if(!house.survey.trade()&&house.use!=3&&house.use!=1)return;
        auto a=house.p;
        if(a.x<x-9||a.y<y-9||a.x>x+w+9||a.y>y+h+9)return;
        orient(house,t,entry);
        Mesh mm;Designer shop(t,land,entry,mm);
        if(house.survey.trade()&&!house.noStep)shop.flags(house,idx);
        XY f=house.endAccess()?house.u*float(house.entryEnd):house.u.left()*-1.f;
        XY p=a+f*(.5f*(house.endAccess()?house.l:house.w));
        printf("kind %d.%d %.1f*%.1f ",house.use,int(house.fabric),house.l,house.w);
        printf("shop %.1f %.1f trade %d f %.3f %.3f line %.1f %.1f paved %d linked %d noDoor %d gap %.2f ",
            a.x+502000,a.y+108000,house.survey.trade(),f.x,f.y,p.x+502000,p.y+108000,
            shop.count.pavedShops,shop.count.highStreet,int(house.noStep),approach(t,p,f));
        for(float v:{.35f,1.25f,2.5f,3.5f,5.5f}){
            auto q=p+f*v;
            int j=t.cell(q.x,q.y);
            printf(" %d/%d/%d/%d/%d",t.source[j],road(t,q),t.source[2*reach::texels+j],t.plotKind(j),
              shop.exclusions.covers(q.x,q.y,xc::places::Solid,.09f));
        }
        puts("");
        if(house.use==3&&std::getenv("ATLAS_WALK_TRACE")){
            ridge::Roof roof(house);
            int n=roof.facadeBays(house,1),i=roof.doorBay(house,1,0,n);
            float span=house.endAccess()?house.w:house.l;
            auto mouth=p+f.left()*(span*((i+.5f)/n-.5f));
            for(float reach=.5f;reach<21.f;reach+=.5f){
                XY q=mouth+f*reach;
                if(!shop.inside(q))break;
                int k=t.cell(q.x,q.y);
                printf("%.1f/%d/%d/%d/%.2f ",reach,road(t,q),shop.cover(q),t.plotKind(k),shop.ground(q)-shop.ground(mouth));
            }
            puts("");
        }
    });
    show(0);
    d.visit=[](const Designer& g,const Lot& lot){
        XY f=lot.u.left()*-1.f;
        auto a=lot.centre+f*(lot.depth*.5f)+lot.u*lot.door;
        printf("door %.2f %.2f h %.0f w %.1f d %.1f span %.1f r %.1f off %.1f ",
              a.x+502000.,a.y+108000.,atan2(f.x,f.y)*57.29578,lot.width,lot.depth,lot.edge,lot.radius,lot.offset);
        if(!lot.radius&&g.inside(a)){
            for(float j=1.22f;j<21.f;j+=1.f){
                auto p=a+f*j;
                if(!g.inside(p)){printf(" outside");break;}
                auto k=g.t.cell(p.x,p.y);
                int bit=600*int(p.y-g.t.y)+int(p.x-g.t.x);
                auto mark=[&](auto& mask){return !mask.empty()&&(mask[bit/64]&(uint64_t{1}<<(bit%64)));};
                printf("%d:%d/%d/%d%c ",int(j),road(g.t,p),g.cover(p),g.t.plotKind(k),
                    g.free(p,true)?'.':mark(g.reserved)?'R':mark(g.planted)?'T':'x');
                if(road(g.t,p)>150)break;
            }
        }
        puts("");
    };
    pilotveg::Sites garden;
    {
        pilotveg::Capture trace(garden,m);
        d.run();
    }
    show(1);
    if(std::getenv("ATLAS_WALK_TRACE")){
        auto print=[&](const char* group,const pilotveg::Sites& roots){
            for(auto& p:roots){
                if(p.x<x||p.x>x+w||p.y<y||p.y>y+h)continue;
                int k=t.cell(p.x,p.y);
                int bit=600*int(p.y-t.y)+int(p.x-t.x);
                bool held=!d.reserved.empty()&&(d.reserved[bit/64]&(uint64_t{1}<<(bit%64)));
                printf("root %s %.2f %.2f h %.2f w %.2f kind %u land %u road %d reserve %d key %u first %u\n",
                       group,p.x+502000.,p.y+108000.,p.h,p.width,p.type,t.plotKind(k),
                       road(t,{p.x,p.y}),int(held),p.key,p.first);
                if(xcfootways::pathNear(t,entry,{p.x,p.y},1.4f))
                    printf("path nearby %u %.2f %.2f\n",p.key,p.x+502000.,p.y+108000.);
            }
        };
        print("garden",garden);
        reach::landscape(t,land,entry,false);
        print("main",t.life.woody);
        reach::landscape(t,land,entry,true);
        print("near",t.facade.woody);
    }
    fprintf(stderr,"courts %d pads %d aprons %d alleys %d side gates %d\n",d.count.courts,d.count.pads,d.count.aprons,d.count.alleys,d.count.sideGates);
    fprintf(stderr,"lots %d cars %d stalls %d plants %d drives %d paths %d entrances at end %d triangles %zu\n",
        d.count.units,d.count.cars,d.count.stalls,d.count.plants,d.count.drives,d.count.paths,d.count.gableDoors,m.size()/3);
}
