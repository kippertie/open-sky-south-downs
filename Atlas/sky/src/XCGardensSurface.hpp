#pragma once
// Included in xcgardens. The 5 m shoreline mesh stitches to the 10 m
// lattice at page boundaries. Use the same heights and diagonal here.
inline float nodeHeight(const reach::Page& t,const Land& land,float x,float y){
    return t.nodeHeight(x,y,land);
}
inline float groundAt(const reach::Page& t,const Land& land,XY p){
    float step=t.pitch();
    float x=t.x+step*std::floor((p.x-t.x)/step),y=t.y+step*std::floor((p.y-t.y)/step);
    float u=(p.x-x)/step,v=(p.y-y)/step;
    auto z=[&](float a,float b){return nodeHeight(t,land,a,b);};
    return u+v<=1.f?(1-u-v)*z(x,y)+u*z(x+step,y)+v*z(x,y+step):
                    (u+v-1)*z(x+step,y+step)+(1-v)*z(x+step,y)+(1-u)*z(x,y+step);
}
// Clip each rectangular property surface against the actual ground
// triangles in page coordinates. Corner heights alone leave a suspended
// or buried drive on changes of slope. Work locally to retain precision.
inline void strip(Mesh& dst,const reach::Page& t,const Land& land,XY start,XY f,
                  float half,float length,float material,Vec3 colour,float lift,float taper=0.f,
                  float head=0.f,float run=0.f){
    XY origin{float(t.x),float(t.y)},v=f.left(),p=start-origin,q=p+f*length;
    float step=t.pitch();
    // Optional skew of the far edge where a frontage meets an angled
    // kerb. The two outer corners still lie on the terrain triangles.
    float extension=std::max(std::abs(taper),std::abs(head));
    if(t.pitches.count){
        float r=.5f*length;
        if(t.pitches.crosses(start.x+r*f.x,start.y+r*f.y,f.x,f.y,half,r+extension))return;
    }
    float dx=half*std::abs(v.x)+std::abs(f.x)*extension,dy=half*std::abs(v.y)+std::abs(f.y)*extension;
    int left=std::max(0,int((std::min(p.x,q.x)-dx)/step));
    int bottom=std::max(0,int((std::min(p.y,q.y)-dy)/step));
    int right=std::min(int(600/step)-1,int((std::max(p.x,q.x)+dx)/step));
    int top=std::min(int(600/step)-1,int((std::max(p.y,q.y)+dy)/step));
    auto z=[&](XY a){return nodeHeight(t,land,a.x+t.x,a.y+t.y);};
    for(int j=bottom;j<=top;++j)for(int i=left;i<=right;++i){
        XY lo{float(i*step),float(j*step)},hi{lo.x+step,lo.y+step};
        XY b{hi.x,lo.y},c{lo.x,hi.y};
        float zb=z(b),zc=z(c);
        for(int upper:{0,1}){
            XY a=upper?hi:lo;
            XY path[2][10]={{p-v*half-f*head,q-v*half-f*taper,q+v*half+f*taper,p+v*half+f*head}};
            int n=4,current=0;
            auto clip=[&](XY axis,float limit){
                auto src=path[current],out=path[1-current];
                if(n<3)return;
                int w=0;XY previous=src[n-1];float d=previous.dot(axis)-limit;
                for(int k=0;k<n;++k){
                    auto point=src[k];float h=point.dot(axis)-limit;
                    if((d<0)!=(h<0))out[w++]=previous+(point-previous)*(d/(d-h));
                    if(h>=0)out[w++]=point;
                    previous=point;d=h;
                }
                n=w;current=1-current;
            };
            float sign=upper?-1.f:1.f;
            clip({sign,0},sign*a.x);
            clip({0,sign},sign*a.y);
            clip({-sign,-sign},-sign*(b.x+b.y));
            if(n<3)continue;
            float za=z(a);
            auto vert=[&](XY k){
                float u=(k.x-lo.x)/step,w=(k.y-lo.y)/step;
                float h=upper?(u+w-1)*za+(1-w)*zb+(1-u)*zc:(1-u-w)*za+u*zb+w*zc;
                float lateral=(k-p).dot(v)/half;
                if(material==6.f)lateral=.5f*(1.f+lateral);
                return Vertex{{k.x+t.x,k.y+t.y,h+lift},{lateral,((k-p).dot(f)+run)/9.f,material},colour,1.75f};
            };
            auto points=path[current];Vertex v0=vert(points[0]),v1=vert(points[1]);
            for(int k=2;k<n;++k){
                Vertex v2=vert(points[k]);
                float area=(v1.p.x-v0.p.x)*(v2.p.y-v0.p.y)-(v1.p.y-v0.p.y)*(v2.p.x-v0.p.x);
                if(area>.001f){dst.push_back(v0);dst.push_back(v1);dst.push_back(v2);}
                v1=v2;
            }
        }
    }
}
