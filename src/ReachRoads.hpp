#pragma once
// Inside reach. Outside Ridge only the two-metre transport survey survives.
// Infer a road axis from three parallel cuts through the same main-road
// mask. Reject junctions, rail, paving and very wide or ambiguous profiles.
namespace roadDetail {
inline void add(const Page& t,const Land& land,Mesh& mesh){
    using ridge::XY;
    if(t.core)return;
    auto route=t.source.data()+texels;
    auto usable=[&](XY p){
        if(p.x<t.x+.4f||p.x>=t.x+599.6f||p.y<t.y+.4f||p.y>=t.y+599.6f)return false;
        auto px=t.at(p.x,p.y);
        return (px&255)>145&&!(px>>31)&&((px>>16)&255)<8;
    };
    // The actual surface uses two triangles per cell, not bilinear
    // heights. Pin each dash to the same diagonal as the page mesh.
    auto height=[&](XY p){
        float d=t.river?5.f:10.f;
        float x0=t.x+d*std::floor((p.x-t.x)/d),y0=t.y+d*std::floor((p.y-t.y)/d);
        float u=(p.x-x0)/d,v=(p.y-y0)/d;
        auto z=[&](float x,float y){
            if(t.river&&(x==t.x||x==t.x+600)&&int(y-t.y)%10)
                return .5f*(t.height(x,y-5,land)+t.height(x,y+5,land));
            if(t.river&&(y==t.y||y==t.y+600)&&int(x-t.x)%10)
                return .5f*(t.height(x-5,y,land)+t.height(x+5,y,land));
            return t.height(x,y,land);
        };
        if(u+v<=1.f)return (1-u-v)*z(x0,y0)+u*z(x0+d,y0)+v*z(x0,y0+d);
        return (u+v-1)*z(x0+d,y0+d)+(1-v)*z(x0+d,y0)+(1-u)*z(x0,y0+d);
    };
    for(int axis=0;axis<2;++axis){
        auto at=[&](int i,int j){return route[axis?i*side+j:j*side+i];};
        auto cut=[&](int x,int j,float& width){
            for(int k:{0,-1,1,-2,2}){
                int i=x+k;
                if(i<2||i>=side-2||at(i,j)!=246)continue;
                int lo=i,hi=i;
                while(lo>0&&at(lo-1,j)==246)--lo;
                while(hi+1<side&&at(hi+1,j)==246)++hi;
                if(!lo||hi+1==side)return -100.f;
                // Edge pixels were area-filtered over four one-metre
                // samples. Keep their fractional coverage on each side.
                float left=at(lo-1,j)/246.f,right=at(hi+1,j)/246.f;
                width=(hi-lo+1+left+right)*2.f;
                return .5f*(lo+hi-left+right);
            }
            return -100.f;
        };
        for(int j=6;j<304;j+=4)for(int i=3;i<304;++i){
            if(at(i,j)!=246||at(i-1,j)==246)continue;
            float w=0,wa=0,wb=0;
            float mid=cut(i,j,w);
            if(mid<5.f||mid>302.f||w<5.6f||w>12.5f)continue;
            int k=int(mid+.5f);
            float a=cut(k,j-2,wa),b=cut(k,j+2,wb);
            if(a<0||b<0||std::abs(w-wa)>1.7f||std::abs(w-wb)>1.7f||
               std::abs(.5f*(a+b)-mid)>.57f)continue;
            float slope=.25f*(b-a);
            // Cross the dominant axis once. Eight-metre stations are
            // aligned to the map origin, including both sides of a seam.
            if(std::abs(slope)>(axis?.94f:1.f))continue;
            float inv=1.f/std::sqrt(1.f+slope*slope);
            float width=w*inv;
            if(width<5.8f||width>8.6f)continue;
            XY f=(axis?XY{1,slope}:XY{slope,1})*inv,n=f.left();
            float cross=.5f*(2.f*mid+a+b)-7.f,along=2.f*j-7.f;
            XY p=axis?XY{t.x+along,t.y+cross}:XY{t.x+cross,t.y+along};
            XY l=p-f*1.24f,r=p+f*1.24f;
            if(!usable(l)||!usable(r)||at(k,j)!=246)continue;
            float u=height(l),v=height(r);
            if(std::abs(v-u)>.47f||std::abs(height(p)-.5f*(u+v))>.033f)continue;
            float light=173+27*ridge::grain(unsigned(j+71*i));
            auto point=[&](XY p){return Vec3{p.x,p.y,height(p)+.052f};};
            ridge::quad(mesh,point(l-n*.084f),point(r-n*.084f),point(r+n*.084f),point(l+n*.084f),
                        {light,light-.5f,light-11});
            // Reflector posts on open stretches. Near houses, use
            // a compact streetlight with an overhanging lantern instead.
            unsigned seed=grove::hashAt(int(p.x),int(p.y));
            if(ridge::grain(seed)>.22f)continue;
            XY out=n*(ridge::grain(seed+1)<.5f?-1.f:1.f);
            XY q=p+out*(width*.5f+1.37f);
            if(!usable(q)||!usable(q+f*.6f)||!usable(q-f*.6f)||
               ((t.at(q.x,q.y)>>8)&255)>7)continue;
            bool urban=false;
            if(!t.built.empty()){
                if(t.built[t.cell(q.x,q.y)].roof)continue;
                for(float d:{6.f,10.f,14.f,18.f}){
                    XY near=q+out*d;
                    if(t.built[t.cell(near.x,near.y)].roof)urban=true;
                }
            }
            float z=height(q),h=urban?6.2f:1.03f;
            auto pos=[&](float i,float j,float k){
                return Vec3{q.x+i*f.x+j*out.x,q.y+i*f.y+j*out.y,z+k};
            };
            auto post=[&](float bottom,float top,Vec3 rgb){
                for(float side:{-.066f,.066f}){
                    auto a=pos(side,side,bottom),b=pos(side,-side,bottom);
                    auto c=pos(-side,-side,bottom);
                    auto d=pos(side,side,top),e=pos(side,-side,top),g=pos(-side,-side,top);
                    if(f.left().dot(out)>0){
                        ridge::quad(mesh,b,a,d,e,rgb);ridge::quad(mesh,c,b,e,g,rgb);
                    }else{
                        ridge::quad(mesh,a,b,e,d,rgb);ridge::quad(mesh,b,c,g,e,rgb);
                    }
                }
            };
            if(urban){
                post(-.13f,h,{112,119,116});
                XY tip=q-out*1.26f;
                auto top=[&](XY p){return Vec3{p.x,p.y,z+h};};
                ridge::quad(mesh,top(q-f*.13f),top(q+f*.13f),top(tip+f*.13f),top(tip-f*.13f),{90,99,95});
                ridge::quad(mesh,top(q-f*.13f),top(tip-f*.13f),top(tip+f*.13f),top(q+f*.13f),{90,99,95});
            }else{
                post(-.14f,.71f,{192,189,173});
                post(.71f,h,{50,54,53});
            }
        }
    }
}
}
