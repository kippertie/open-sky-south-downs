#pragma once
// Local model axes match Body: right, forward, up in metres.
namespace {
struct Tractor {
    Body frame;
    void panel(P a,P b,P c,P d,P paint){
        auto n=norm(cross(b-a,c-a));
        frame.v(a,n,paint);frame.v(b,n,paint);frame.v(c,n,paint);
        frame.v(a,n,paint);frame.v(c,n,paint);frame.v(d,n,paint);
    }
    void box(P at,P half,P paint){
        auto p=[&](float x,float y,float z){return at+P{x*half.x,y*half.y,z*half.z};};
        P a=p(-1,-1,-1),b=p(1,-1,-1),c=p(1,1,-1),d=p(-1,1,-1);
        P e=p(-1,-1,1),f=p(1,-1,1),g=p(1,1,1),h=p(-1,1,1);
        panel(a,b,f,e,paint);panel(b,c,g,f,paint);
        panel(c,d,h,g,paint);panel(d,a,e,h,paint);
        panel(e,f,g,h,paint);
    }
    // Rolled edges on the roof, bonnet and front counterweight.
    void bevel(P c,P h,P paint,float inset,float drop,float slope=0){
        auto p=[&](int layer,int side,int end){
            float w=h.x-(layer==2?inset:0),l=h.y-(layer==2?inset:0);
            float z=layer?h.z-(layer==2?0:drop)-slope*end:-h.z;
            return c+P{side*w,end*l,z};
        };
        for(int i=0;i<2;i++)for(int s:{-1,1}){
            panel(p(i,-s,-s),p(i,s,-s),p(i+1,s,-s),p(i+1,-s,-s),paint);
            panel(p(i,s,-s),p(i,s,s),p(i+1,s,s),p(i+1,s,-s),paint);
        }
        panel(p(2,-1,-1),p(2,1,-1),p(2,1,1),p(2,-1,1),paint);
    }
    void wheel(P hub,float steering,float radius,float half,double distance,bool near,P rim){
        P left{std::cos(steering),std::sin(steering),0},ahead{-left.y,left.x,0};
        int steps=near?16:8;
        auto axis=[&](int index){
            double a=distance/radius+tau*index/steps;
            return ahead*float(std::sin(a))+up*float(std::cos(a));
        };
        P rubber{.065f,.061f,.058f};
        float side=hub.x>0?1.f:-1.f;
        P offset=left*half;
        for(int i=0;i<steps;i++){
            P u=axis(i),v=axis(i+1);
            P a=hub+u*radius,b=hub+v*radius;
            panel(a-offset,a+offset,b+offset,b-offset,rubber);
            P n=left*side,outer=hub+offset*side;
            P f=side>0?v:u,g=side>0?u:v;
            auto triangle=[&](P p,P q,P r,P colour){
                frame.v(p,n,colour);frame.v(q,n,colour);frame.v(r,n,colour);
            };
            if(near){
                float bore=radius*.49f;
                P stud=outer+n*.035f;
                triangle(stud,stud+f*(bore*.35f),stud+g*(bore*.35f),rim*.74f);
                auto annulus=[&](P in,P out,float a,float b,P paint){
                    triangle(in+g*a,in+f*a,out+g*b,paint);
                    triangle(out+g*b,in+f*a,out+f*b,paint);
                };
                annulus(stud,outer-n*.047f,bore*.35f,bore*.71f,rim*.94f);
                annulus(outer-n*.047f,outer,bore*.71f,bore*.81f,rim*.6f);
                annulus(outer,outer,bore*.81f,bore,rim*1.06f);
                // A dusty shoulder runs around the tyre and the tread bars
                // wrap down onto the sidewall.
                P shoulder=outer+n*.009f;
                annulus(shoulder,shoulder,radius*.806f,radius*.93f,rubber*1.49f);
                triangle(shoulder+g*(radius*.84f),shoulder+f*(radius*.91f),
                         outer+g*(radius*1.032f),rubber*2.8f);
                triangle(outer+g*bore,outer+f*bore,outer+g*radius,rubber);
                triangle(outer+g*radius,outer+f*bore,outer+f*radius,rubber);
                P raised{.121f,.113f,.095f};
                P tread=(v-u)*(.15f*radius),stagger=(v-u)*(.4f*radius);
                P edge=a+u*.027f;
                panel(edge+stagger-offset,edge,edge+tread,edge+stagger-offset+tread,raised);
                panel(edge,edge+offset+stagger,edge+offset+stagger+tread,edge+tread,raised);
            }else triangle(outer,outer+f*radius,outer+g*radius,rubber);
        }
    }

    void draw(unsigned seed,double distance,float steering,bool near,bool middle){
        static constexpr P paint[]={{.235f,.363f,.164f},{.224f,.324f,.432f},
                                    {.61f,.185f,.107f},{.219f,.372f,.124f}};
        P colour=paint[seed%4],steel{.226f,.23f,.205f},glass{.203f,.289f,.312f};
        P rim=seed%4==3?P{.754f,.557f,.165f}:P{.67f,.659f,.597f};
        P cab=seed%3==2?colour:P{.81f,.812f,.759f};
        P implement=seed%3==0?P{.585f,.22f,.129f}:P{.56f,.455f,.174f};
        // Engine cover, raised glazed cab and a folded steel frame.
        box({0,.12f,.789f},{.50f,2.02f,.26f},steel);
        box({0,-.886f,1.227f},{.762f,.911f,.54f},colour);
        if(near){
            bevel({0,1.02f,1.39f},{.626f,1.16f,.402f},colour,.115f,.153f,.109f);
            bevel({0,-.865f,3.047f},{.882f,.963f,.095f},cab,.095f,.086f);
        }else{
            box({0,1.02f,1.373f},{.626f,1.16f,.361f},colour);
            box({0,-.865f,3.041f},{.824f,.963f,.075f},cab);
        }
        box({0,-.874f,2.34f},{.738f,.839f,.64f},glass);
        float lift=.25f+std::min(.41f,steering*1.26f);
        box({0,-2.72f,lift+.128f},{.12f,.877f,.083f},steel);
        box({0,-3.71f,lift},{2.38f,.61f,.119f},implement);
        if(!middle){
            for(float s:{-1.f,1.f}){
                box({s*.924f,-1.12f,.79f},{.316f,.805f,.781f},dark);
                box({s*.912f,1.55f,.557f},{.228f,.569f,.558f},dark);
            }
            return;
        }
        for(float s:{-1.f,1.f}){
            wheel({s*.924f,-1.12f,.846f},0,.846f,.321f,distance,near,rim);
            wheel({s*.913f,1.55f,.603f},steering,.603f,.237f,distance,near,rim);
            if(!near){
                box({s*.99f,-1.101f,1.785f},{.289f,.491f,.061f},colour);
                continue;
            }
            auto arch=[](float d,float side,float radius){
                return P{side,-1.12f+radius*std::sin(d),.846f+radius*std::cos(d)};
            };
            for(int j=-4;j<3;j++){
                float a=.269f*j,b=a+.269f;
                float l=s<0?-1.3f:.698f,r=s<0?-.698f:1.3f;
                panel(arch(a,l,.97f),arch(a,r,.97f),arch(b,r,.97f),arch(b,l,.97f),colour);
                if(s<0)std::swap(a,b);
                panel(arch(a,s*1.3f,.908f),arch(b,s*1.3f,.908f),
                      arch(b,s*1.3f,.97f),arch(a,s*1.3f,.97f),colour*.82f);
            }
            // Reflected sky at the top of the glass, gasket, door and mirror.
            P bright=glass*1.46f;
            P a{s*.743f,-1.706f,2.75f},b{s*.743f,-.039f,2.47f};
            P c{s*.743f,-.039f,2.98f},d{s*.743f,-1.706f,2.98f};
            if(s>0)panel(a,b,c,d,bright);else panel(b,a,d,c,bright);
            for(float y:{-1.692f,-1.035f,-.056f})
                box({s*.737f,y,2.347f},{.037f,.041f,.651f},dark*1.75f);
            box({s*.752f,-.867f,1.88f},{.026f,.814f,.035f},dark*1.53f);
            box({s*.75f,-.903f,2.014f},{.043f,.09f,.027f},rim);
            frame.rod({s*.736f,-.048f,2.899f},{s*1.063f,.104f,2.796f},.028f,.022f,dark);
            box({s*1.064f,.126f,2.697f},{.076f,.041f,.118f},dark);
            for(int n=0;n<3;n++)box({s*.743f,-.148f,.47f+.299f*n},{.154f,.19f,.038f},steel);
            // Engine vents, lettering strip and lights.
            box({s*.625f,.797f,1.337f},{.009f,.443f,.106f},dark*1.46f);
            for(int j=0;j<5;j++)box({s*.637f,.448f+j*.171f,1.337f},{.009f,.027f,.10f},steel);
            box({s*.629f,1.112f,1.49f},{.008f,.654f,.024f},rim);
            box({s*.433f,2.216f,1.417f},{.11f,.031f,.071f},{.82f,.809f,.717f});
            box({s*1.05f,-1.931f,1.426f},{.128f,.043f,.069f},{.68f,.113f,.062f});
            // Three-point linkage and working ribs of the rear packer.
            frame.rod({s*.451f,-1.67f,.745f},{s*.737f,-3.49f,lift+.09f},.061f,.049f,steel);
            frame.rod({0,-2.93f,lift+.76f},{s*.89f,-3.56f,lift+.11f},.041f,.046f,implement);
            for(int k=0;k<4;k++)
                box({s*(.294f+.587f*k),-3.68f,lift+.168f},{.04f,.593f,.052f},steel);
            box({s*2.12f,-3.718f,lift+.185f},{.165f,.21f,.058f},implement);
        }
        if(near){
            box({0,2.193f,1.335f},{.531f,.036f,.17f},dark*1.26f);
            bevel({0,2.352f,.86f},{.67f,.222f,.132f},steel,.075f,.068f);
            frame.rod({.647f,.294f,1.312f},{.647f,.294f,2.74f},.074f,.067f,dark*2.f,8);
            frame.rod({.647f,.294f,2.74f},{.647f,.35f,2.987f},.051f,.058f,dark);
            frame.rod({-.632f,-1.38f,3.09f},{-.632f,-1.38f,3.27f},.099f,.065f,{.94f,.46f,.053f},8);
            box({0,-.863f,3.157f},{.393f,.413f,.018f},cab*.861f);
            frame.rod({0,-1.8f,1.16f},{0,-2.93f,lift+.76f},.059f,.041f,steel);
            frame.rod({-2.36f,-4.164f,lift},{2.36f,-4.164f,lift},.208f,.208f,steel,9);
            box({0,-3.58f,lift+.214f},{2.32f,.074f,.08f},implement);
        }
    }
};

void workFields(const std::vector<fieldwork::Track>& plots,const Land& land,Axis observer,double time,Mesh& out,const reach::Page* page=nullptr){
    auto terrain=[&](double x,double y){
        return page?fieldroll::floorAt(*page,x,y,land):land.meshHeight(x,y);
    };
    for(auto& row:plots){
        if(std::hypot(observer.x-row.centre.x,observer.y-row.centre.y)>2030.)continue;
        double travel=time*row.speed+row.phase*row.circuit();
        auto p=row.at(travel);
        Axis pos=p.origin,F=p.forward,R{F.y,-F.x,0};
        auto floor=[&](double x,double y){
            Axis v=pos+R*x+F*y;return terrain(v.x,v.y);
        };
        double fl=floor(-.91,1.55),fr=floor(.91,1.55),bl=floor(-.924,-1.12),br=floor(.924,-1.12);
        pos.z=(fl+fr+bl+br)*.25;
        F.z=(fl+fr-bl-br)/(2*2.67);R.z=(fr-fl+br-bl)/(2*(.91+.924));
        pos.z-=.215*F.z;
        double range=(pos-observer).length();
        if(range>1850)continue;
        F=F.unit();Axis U=R.cross(F).unit();R=F.cross(U);
        auto vec=[](Axis v){return P{float(v.x),float(v.y),float(v.z)};};
        Tractor model{{out,vec(pos),vec(R),vec(F),vec(U)}};
        model.draw(row.seed,travel,float(p.steer),range<242.,range<650.);
        if(range>720)continue;
        // A compact contact shadow at the wheels and the working tool.
        auto vertex=[&](double x,double y){
            Axis q=pos+R*x+F*y;
            out.push_back({{float(q.x),float(q.y),float(terrain(q.x,q.y))+.055f},
                           up,{.37f,.40f,.43f},0});
        };
        auto patch=[&](double width,double lo,double hi){
            vertex(-width,lo);vertex(width,lo);vertex(width,hi);
            vertex(-width,lo);vertex(width,hi);vertex(-width,hi);
        };
        patch(1.12,-1.89,0);patch(.99,0,2.14);patch(2.28,-4.22,-3.18);
    }
}
} // namespace
