#pragma once
// Build the lower-detail ridge around the original detailed rectangle.
// A 300 m square has the same 60 m perimeter whichever interior we choose.
// Group blocks into 600 m batches for frustum culling.
namespace relief {
template<class VertexAt>
inline void append(Scene& scene,VertexAt vertex){
    Mesh& dst=scene.world;
    constexpr int block=300,span=600;
    auto tri=[&](const Vertex& a,const Vertex& b,const Vertex& c){
        dst.push_back(a);dst.push_back(b);dst.push_back(c);
    };
    auto H=[&](int x,int y){return scene.land.height(x,y);};
    auto make=[&](int x,int y){
        Vertex v=vertex(x,y);
        // Share the straight edge of an adjoining 300 m outer cell.
        // Otherwise a real slope on the coarse side leaves sky showing
        // through the five shorter edges of the transition patch.
        if(RangeGrid::outside(x,y)>250.){
            auto snap=[&](int u,int other,bool cross){
                int q=int(std::floor(double(u)/block))*block;
                auto out=[&](int side){return cross?RangeGrid::outside(q+150,other+side):RangeGrid::outside(other+side,q+150);};
                if(out(150)<=block*1.5&&out(-150)<=block*1.5)return;
                double a=cross?H(q,other):H(other,q);
                double b=cross?H(q+block,other):H(other,q+block);
                v.p.z=float(a+(b-a)*(u-q)/block);
            };
            if(x%block==0&&y%block)snap(y,x,false);
            if(y%block==0&&x%block)snap(x,y,true);
        }
        return v;
    };
    for(int Y=-33600;Y<62400;Y+=span)for(int X=-60000;X<84000;X+=span){
        int first=int(dst.size());
        for(int y=Y;y<Y+span;y+=block)for(int x=X;x<X+span;x+=block){
            if(x>=0&&x<24000&&y>=0&&y<9000)continue;
            if(RangeGrid::outside(x+150,y+150)>block*1.5){
                auto a=make(x,y),b=make(x+300,y),c=make(x,y+300),d=make(x+300,y+300);
                tri(a,b,c);tri(c,b,d);continue;
            }
            auto centre=make(x+150,y+150);
            Vertex grid[6][6];
            double low=centre.p.z,high=low;
            for(int i=0;i<=5;i++)for(int j=0;j<=5;j++){
                if(i&&j&&i<5&&j<5)continue;
                auto& v=grid[i][j]; v=make(x+60*i,y+60*j);
                low=std::min(low,double(v.p.z));high=std::max(high,double(v.p.z));
            }
            const bool steep=high-low>26.;
            if(steep){
                for(int i=1;i<5;i++)for(int j=1;j<5;j++)grid[i][j]=make(x+60*i,y+60*j);
                for(int i=0;i<5;++i)for(int j=0;j<5;++j){
                    auto& a=grid[i][j];auto& b=grid[i+1][j];auto& c=grid[i][j+1];auto& d=grid[i+1][j+1];
                    if(high-low>46.){
                        auto m=make(x+i*60+30,y+j*60+30);
                        tri(a,b,m);tri(b,d,m);tri(d,c,m);tri(c,a,m);
                    }else{tri(a,b,c);tri(c,b,d);}
                }
            }else for(int i=0;i<5;++i){
                tri(grid[i][0],grid[i+1][0],centre);
                tri(grid[5][i],grid[5][i+1],centre);
                tri(grid[i+1][5],grid[i][5],centre);
                tri(grid[0][i+1],grid[0][i],centre);
            }
        }
        if(int(dst.size())!=first)scene.patches.push_back({{float(X+300),float(Y+300),float(H(X+300,Y+300))},
            520.f,16500.f,{first,int(dst.size())-first}});
    }
}
}
