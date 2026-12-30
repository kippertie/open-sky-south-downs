// Windows remain dark at a distance. Close views reveal recessed
// opening lights, a handrail and occasional seats and passengers.
void saloon(double sideSign,double w,double from,double to,double low,double high,int count,
            bool tour,bool upstairs,int style){
    double y=w*sideSign,span=(to-from)/count,ht=high-low;
    auto panel=[&](double pad,double x,double u,double a,double b,P col,float mat=glass){
        double face=y+pad*sideSign;
        if(sideSign<0)std::swap(x,u);
        side(face,x,u,low+ht*a,low+ht*b,col,mat);
    };
    if(lod<=1){
        panel(.012,from,to,.0,1.,glazing);
        if(lod)for(int j=1;j<count;j++){
            double x=from+span*j;
            panel(.022,x-.037,x+.037,.0,1.,ink,blacktop);
        }
        return;
    }
    panel(.007,from,to,.0,1.,ink,blacktop);
    for(int j=0;j<count;j++){
        double x=from+span*j+.041,u=from+span*(j+1)-.039;
        if(u<=x)continue;
        double h=upstairs?.13:tour?.19:.233;
        P dark=upstairs?P{29,40,47}:P{27,38,45};
        P clear=upstairs?P{46,58,64}:tour?P{37,50,61}:P{47,62,70};
        panel(.012,x,u,.049,h,dark);
        panel(.012,x,u,h,.934,clear);
        if(lod>=3){
            if(!tour){
                if((j+style)%5!=1){
                    panel(.017,x,u,.723,.752,ink,blacktop);
                    panel(.018,x+.566*(u-x),x+.566*(u-x)+.034,.739,.96,ink,blacktop);
                    panel(.02,x+.177*(u-x),x+.368*(u-x),.754,.781,hubTone,steel);
                }
            }else{
                panel(.017,x,u,.857,.94,glazing);
                panel(.018,x,x+.074,.278,.896,P{57,71,84});
                panel(.018,x+.075,x+.107,.287,.898,ink);
            }
            for(int k=0;k<2;k++){
                double mid=x+(k?.757:.228)*(u-x);
                double breadth=std::min(.097,.14*(u-x));
                P chair=upstairs?P{34,44,51}:P{29,44,56};
                panel(.016,mid-breadth,mid+breadth,.084,.354,chair);
                panel(.021,mid-breadth*.887,mid+breadth*.887,.35,.384,tour?P{68,81,88}:chair);
                uint32_t hash=toss(j*1531u+67u*k+751u*style+217u*upstairs+117*(sideSign<0));
                if(hash%9>(tour?4:2))continue;
                double pos=mid+.119;
                if(pos+.081>u)pos=u-.091;
                V t{pos,y+.024*sideSign,low+.411*ht};
                double ht2=.116*std::min(1.,ht);
                dome(t,{.092,.009,ht2},hash%4==0?P{70,64,55}:P{54,55,55},glass,6,3,.051);
                dome(t+V{-.022,.006*sideSign,ht2*.53},{.092,.009,.073},P{29,40,47},glass,6,3,.09);
                panel(.025,pos-.128,pos+.082,h-.041,.337,P{32,42,46});
            }
            if(!tour&&j%4==2)
                panel(.026,x+.155*(u-x),x+.155*(u-x)+.028,.086,.899,P{109,94,58},steel);
        }
    }
}
void platform(double from,double to,double top,double w,bool coach){
    double low=coach?.349:.284;
    side(w+.066,from,to,low,top,ink,blacktop);
    if(lod<=1)return;
    int n=coach?1:2;
    for(int k=0;k<n;k++){
        double x=from+.047+(to-from)*k/n,b=from-.047+(to-from)*(k+1)/n;
        side(w+.073,x,b,low+.147,top-.088,glazing,glass);
        side(w+.082,x,b,low+.204,1.014,P{28,43,49},glass);
        side(w+.087,x+.021,b-.024,1.054,1.071,gold);
        if(lod>=3){
            side(w+.094,x+.048,x+.075,.543,top-.153,hubTone,steel);
            side(w+.095,x+.049,x+.081,.881,1.413,gold,paint);
            for(int i=0;i<2;i++)
                side(w+.098,x+.101,b-.061,low+.153+i*.171,low+.176+i*.171,hubTone,steel);
        }
    }
    box({(from+to)*.5,w+.021,low},{.5*(to-from),.065,.041},rubber,blacktop);
}
void destination(double x,double w,double z,bool doubleDeck,int style){
    end(x,-w,w,z,z+.304,ink,blacktop);
    if(lod<1)return;
    // Keep the front blind dark between small amber groups. A route
    // number uses a few actual segments, legible at kerb height.
    if(lod==1){end(x+.011,-.752,.326,z+.084,z+.192,gold,lens);return;}
    if(lod==2)for(int j=0;j<6;j++){
        double m=-w*.784+.182*j;
        end(x+.017,m,m+.138,z+.147,z+.211,gold,lens);
    }
    if(lod==3){
        // Bitmaps for a handful of common generic destination words.
        constexpr unsigned city[]={0x7927,0x7497,0x7492,0x5a92};
        constexpr unsigned park[]={0x6ba4,0x2bed,0x6bad,0x5bad};
        constexpr unsigned quay[]={0x6ba4,0x7b6f,0x6bad,0x7492};
        const auto word=doubleDeck?(style?park:city):(style?city:quay);
        for(int k=0;k<4;k++)for(int row=0;row<5;row++)for(int col=0;col<3;col++){
            if(!(word[k]&(1<<(14-row*3-col))))continue;
            double y=-.046+k*.132+col*.031,h=z+.216-row*.034;
            end(x+.014,y-.026,y,h,h+.027,gold,lens);
        }
    }
    // Positive lateral distances read to the right from the front.
    constexpr int digits[]={0x3f,6,0x5b,0x4f,0x66,0x6d,0x7d,7,0x7f,0x6f};
    for(int k=0;k<2;k++){
        double a=-w+.116+k*.145,b=a+.106,top=z+.257,mid=z+.149,base=z+.045;
        int mask=digits[k?(doubleDeck?6:4):(style?7:2)];
        for(int j=0;j<7;++j){
            if(!(mask&(1<<j)))continue;
            bool left=j==4||j==5;
            double m=j==0?top:j==3?base:mid;
            if(j==0||j==3||j==6)end(x+.016,a,b,m-.009,m+.009,gold,lens);
            else end(x+.014,left?a:b-.019,left?a+.019:b,
                (j==1||j==5)?mid:base,(j==1||j==5)?top:mid,gold,lens);
        }
    }
}
