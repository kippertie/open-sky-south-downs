#pragma once
// Private gardens use the clear rectangle belonging to one frontage.
// Keep small fittings local to the near geometry. No extra scenery files.
inline void Designer::storeShed(XY door,XY f,float half,float run,float z,uint32_t key){
    auto u=f.left()*-1.f;
    auto pos=[&](float x,float y,float h){
        auto q=door+u*x+f*y;
        return Vec3{q.x,q.y,z+h};
    };
    auto pick=[&](unsigned i){return grain(key+337u*i);};
    float high=1.85f+.20f*pick(1);
    float ridgeHeight=high+.27f+pick(2)*.27f;
    float colour=pick(4);
    Vec3 body=colour<.21f?Vec3{92,106,94}:colour<.54f?Vec3{126,91,68}:
            colour<.76f?Vec3{122,110,88}:Vec3{148,125,98};
    Vec3 eave=ridge::scaled(body,pick(11)<.29f?1.36f:.70f);
    Vec3 felt=pick(6)<.65f?Vec3{74,76,71}:Vec3{78,93,83};
    auto wall=dst.size();
    auto cladding=[&](float x0,float y0,float x1,float y1){
        ridge::quad(dst,pos(x0,y0,-.37f),pos(x1,y1,-.37f),pos(x1,y1,high),pos(x0,y0,high),body,.61f);
    };
    cladding(-half,0,half,0);cladding(half,0,half,run);
    cladding(half,run,-half,run);cladding(-half,run,-half,0);
    ridge::triangle(dst,pos(-half,0,high),pos(half,0,high),pos(0,0,ridgeHeight),body);
    ridge::triangle(dst,pos(half,run,high),pos(-half,run,high),pos(0,run,ridgeHeight),body);
    finishSides(wall,door,u,z,ridge::Boards,key);
    for(float side:{-1.f,1.f}){
        float l=side<0?-half-.105f:0,r=side<0?0:half+.105f;
        float a=side<0?high-.016f:ridgeHeight+.064f,b=side<0?ridgeHeight+.064f:high-.016f;
        ridge::quad(dst,pos(l,-.126f,a),pos(r,-.126f,b),pos(r,run+.126f,b),pos(l,run+.126f,a),
                    ridge::scaled(felt,side<0?1.11f:.95f));
        ridge::quad(dst,pos(l,-.126f,a-.092f),pos(r,-.126f,b-.092f),pos(r,-.126f,b),pos(l,-.126f,a),eave);
        ridge::quad(dst,pos(r,run+.126f,b-.092f),pos(l,run+.126f,a-.092f),pos(l,run+.126f,a),pos(r,run+.126f,b),eave);
        float x=(half+.105f)*side;
        float s=side<0?run+.126f:-.126f,t0=run-s;
        ridge::quad(dst,pos(x,s,high-.109f),pos(x,t0,high-.109f),pos(x,t0,high-.016f),pos(x,s,high-.016f),eave);
    }
    auto face=[&](float l,float r,float low,float top,float y,Vec3 tint){
        ridge::quad(dst,pos(l,y,low),pos(r,y,low),pos(r,y,top),pos(l,y,top),tint,.85f);
    };
    Vec3 trim=pick(15)<.31f?Vec3{199,197,178}:ridge::scaled(body,1.28f);
    face(-.492f,.492f,.016f,1.849f,-.045f,trim);
    face(-.427f,.427f,.061f,1.782f,-.069f,ridge::scaled(body,.76f));
    for(float y:{.30f,1.53f})face(-.422f,.419f,y,y+.082f,-.085f,body);
    if(run>1.85f){
        float side=pick(9)<.5f?-1.f:1.f;
        auto window=[&](float h,float d,float x0,Vec3 col){
            float x=side*(half+x0);
            float l=.51f*run-d*side,r=.51f*run+d*side;
            ridge::quad(dst,pos(x,l,1.25f-h),pos(x,r,1.25f-h),pos(x,r,1.25f+h),pos(x,l,1.25f+h),col);
        };
        window(.32f,run*.296f,.018f,trim);
        window(.267f,run*.265f,.039f,{62,81,87});
        window(.277f,.029f,.061f,trim);
    }
    ++count.outhouses;
}

inline void Designer::finishGarden(const Garden& g){
    auto pick=[&](unsigned n){return grain(g.seed+1787u*(37u+n));};
    XY f=g.f,u=f.left();
    auto at=[&](float x,float y){return g.p+u*x+f*y;};
    float use=t.plotKind(t.cell(g.p.x,g.p.y));
    if(use>=3||(field&&airside(at(0,g.depth*.5f))))return;
    auto space=[&](XY p,float radius){
        return inside(p,1.52f+radius)&&free(p,true)&&!atDrive(p)&&!airside(p)&&
          !xcfootways::near(t,entry,p,radius+.51f)&&!xcfootways::pathNear(t,entry,p,radius+.34f);
    };
    // A small, level patch of returns above a clear lawn can indicate
    // a shed. A large tree, clipped boundary or open surveyed lawn cannot.
    bool shed=false;
    float sign=pick(6)<.5f?-1.f:1.f;
    float offset=(g.half-.85f)*(.4f+.39f*pick(1))*sign;
    float stop=g.depth-1.48f;
    float xrad=.89f+.32f*pick(3),span=1.66f+.96f*pick(4);
    float width=g.half-xrad-.96f;
    if(g.depth-g.patio>span+4.35f&&width>.24f&&pick(7)<.51f){
        float depth=g.depth-span-1.39f-.73f*pick(8);
        for(float side:{sign,-sign}){
            auto base=at(width*side,depth);
            float z=ground(base+f*(span*.5f));
            int usable=0,raised=0,open=0;
            for(int i=0;i<4;++i)for(int j=0;j<4;++j){
                XY q=base+u*((xrad+.13f)*(i*(2.f/3.f)-1.f))+f*((span+.24f)*j/3.f-.12f);
                if(!space(q,.075f)||std::abs(ground(q)-z)>.229f||cover(q)>7)continue;
                int h=t.native?t.native->blocker(int(q.x-t.x-.5f),int(q.y-t.y-.5f)):-1;
                if(h>=8&&h<=23)++raised;
                if(h>=0&&h<5)++open;
                ++usable;
            }
            if(usable!=16||!space(base-f*.63f,.32f))continue;
            if(t.native?(raised<4||raised>14||open<2):(pick(88)>.14f||use==0))continue;
            storeShed(base,f,xrad,span,z,g.seed);
            offset=width*side;stop=depth;sign=side;shed=true;
            break;
        }
    }
    // A path runs from paving towards a shed or a far gate. Check both
    // verges to avoid threading a new path through existing planting.
    if((shed||pick(14)<(g.patio>0?.45f:.18f))&&g.depth>6.16f){
        float start=g.patio>0?g.patio:.36f;
        float radius=.282f+.154f*pick(9);
        float run=stop-start;
        if(!shed&&std::abs(offset)>g.half*.49f)offset*=.72f;
        for(float d=.54f;d<run;d+=.68f){
            auto q=at(offset,start+d);
            if(!space(q,radius)||cover(q)>2||!free(q-u*radius,true)||!free(q+u*radius,true)){
                run=0;break;
            }
        }
        if(run>2.3f){
            Vec3 colour=pick(13)<.25f?Vec3{.436f,.329f,.248f}:Vec3{.482f,.466f,.432f};
            strip(dst,t,land,at(offset,start),f,radius,run,9.25f+pick(24)*.17f,colour,.056f);
            ++count.gardenPaths;
        }
    }
    // Low flower and kitchen beds vary in width and number. Their rims
    // follow the ground independently at each end. Leave the path clear.
    if(g.half<2.36f||g.depth-g.patio<5.71f||pick(36)>.42f)return;
    float dx=.34f+.24f*pick(32);
    float side=-sign*(g.half-dx-.84f);
    if(std::abs(side-offset)<dx+.63f)return;
    float run=std::min((g.depth-g.patio-2.55f)*.5f,1.55f+1.06f*pick(38));
    if(run<1.46f)return;
    for(int i=0;i<(pick(20)<.62f?2:1);++i){
        float d=g.patio+.64f+float(i)*(run+.48f);
        float z0=ground(at(side,d)),z1=ground(at(side,d+run));
        if(std::abs(z1-z0)>.29f)continue;
        bool good=true;
        for(int j=0;j<4;++j)for(float k:{-dx,0.f,dx}){
            auto q=at(side+k,d+run*j/3.f);
            float h=z0+(z1-z0)*j/3.f;
            if(!space(q,.085f)||cover(q)>2||std::abs(ground(q)-h)>.157f)good=false;
        }
        if(!good)continue;
        auto p=[&](float x,float y,float up){
            XY q=at(side-x,d+y*run);
            return Vec3{q.x,q.y,z0+(z1-z0)*y+up};
        };
        auto A=p(-dx,0,.185f),B=p(dx,0,.185f),C=p(dx,1,.185f),D=p(-dx,1,.185f);
        Vec3 timb=pick(37)<.46f?Vec3{131,114,89}:Vec3{110,92,77};
        ridge::quad(dst,p(-dx,0,-.18f),p(dx,0,-.18f),B,A,timb,.54f);
        ridge::quad(dst,p(dx,0,-.18f),p(dx,1,-.18f),C,B,timb,.54f);
        ridge::quad(dst,p(dx,1,-.18f),p(-dx,1,-.18f),D,C,timb,.54f);
        ridge::quad(dst,p(-dx,1,-.18f),p(-dx,0,-.18f),A,D,timb,.54f);
        ridge::quad(dst,A,B,C,D,{91,72,54});
        for(int j=0;j<3;++j){
            if(pick(57+2*i+j)>.82f||count.plants>=plantLimit)continue;
            float x=(pick(31+5*i+j)-.5f)*.18f;
            auto q=at(side+x,d+run*(.18f+.31f*j));
            shrub(q,.39f+.31f*pick(43+i*3+j),g.seed+313u*i+3331u*j);
            ++count.plants;
        }
        ++count.beds;
    }
}
