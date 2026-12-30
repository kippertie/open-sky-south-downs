// The outline, long axis and neighbouring clear sides come from the plan.
// Livery, end glazing, kitchen windows and steps are illustrative.
if(h.use==6&&h.fit){
    if(height<1.94f||x<1.34f||y<.93f)return;
    const bool van=mobile(h);
    float family=grain(key+457),state=grain(key+553);
    Vec3 trim=family<.18f?Vec3{84,88,85}:Vec3{208,204,191};
    Vec3 skirt=state<.44f?Vec3{106,103,89}:state<.69f?Vec3{97,106,101}:Vec3{130,126,116};
    Vec3 accent=family<.25f?Vec3{71,96,97}:family<.43f?Vec3{140,105,88}:
                family<.62f?Vec3{101,124,103}:family<.8f?Vec3{78,95,118}:Vec3{166,160,134};
    float floor=std::min(eave-2.112f,std::max(z+.114f,highest-.064f)+(van?.352f:.076f));
    const int access=h.survey.openSide();
    float centreFixed=(std::abs(h.u.x)>.66f?h.u.x:h.u.y);
    int lounge=(centreFixed>0)==(grain(key+286)>.37f)?1:3;
    if(h.survey.obstructed(lounge)||access==lounge)lounge^=2;
    for(int side=0;side<4;++side){
        bool gable=(side&1)!=0,front=access==side;
        float s=side<2?1.f:-1.f,a=gable?y:x,b=gable?x:y;
        auto point=[&](float u,float out,float hgt){
            return gable?pt(s*(b+out),s*u,hgt):pt(s*u,-s*(b+out),hgt);
        };
        auto band=[&](float i,float j,float offset,float lo,float hi,Vec3 c){
            quad(m,point(i,offset,lo),point(j,offset,lo),point(j,offset,hi),point(i,offset,hi),c);
        };
        if(!rise)band(-a-.04f,a+.04f,.044f,eave-.164f,eave+.012f,trim);
        if(h.survey.obstructed(side))continue;
        band(-a,a,.04f,lowest-.23f,floor,scaled(skirt,.79f));
        band(-a,a,.051f,floor-.023f,floor+.067f,skirt);
        if(van&&state<.738f)band(-a,a,.042f,floor+.455f,floor+.53f,accent);
        auto pane=[&](float u,float r,float lo,float hi,int tile,Vec3 tone){
            if(r<.177f||std::abs(u)+r+.06f>a||hi<lo+.31f)return;
            band(u-r-.046f,u+r+.046f,.076f,lo-.051f,hi+.05f,trim);
            band(u-r,u+r,.108f,lo,hi,tone);opening(m,tile);
        };
        float top=std::min(eave-.225f,floor+2.05f);
        float start=-a+.239f,end=a-.239f;
        if(front&&a>1.02f){
            float sign=family<.47f?1.f:-1.f;
            float u=sign*std::clamp(a*.45f-.12f,0.f,a-.69f);
            auto on=point(u,.321f,0);
            float ground=sample(XY{on.x,on.y});
            if(top-std::max(ground,floor)>1.49f){
                pane(u,.426f,floor+.046f,top,Door,van&&state<.58f?Vec3{177,175,163}:accent);
                if(floor>ground+.131f){
                    int steps=(floor-ground>.379f)?2:1;
                    for(int k=0;k<steps;++k){
                        float hi=floor-.057f-k*.179f;
                        float d=.326f+.245f*k;
                        Vec3 cap={147,140,124};
                        band(u-.535f,u+.535f,d,ground-.157f,hi,scaled(cap,.7f));
                        quad(m,point(u-.535f,d,hi),point(u+.535f,d,hi),
                               point(u+.535f,d-.318f,hi),point(u-.535f,d-.318f,hi),cap);
                        for(float l:{-1.f,1.f}){
                            float i=u+l*.535f;
                            float from=l>0?d:d-.318f,to=l>0?d-.318f:d;
                            quad(m,point(i,from,ground-.157f),point(i,to,ground-.157f),
                                   point(i,to,hi),point(i,from,hi),skirt);
                        }
                    }
                }
            }
            if(sign<0)start=u+.692f;else end=u-.692f;
        }
        float length=end-start;
        if(length<.512f)continue;
        bool room=(van&&side==lounge)||(!van&&front);
        if(room){
            int n=length>3.59f?3:length>1.94f?2:1;
            float span=std::min(1.56f,length/n);
            for(int i=0;i<n;++i){
                float u=.5f*(start+end)+(i+.5f-n*.5f)*span;
                pane(u,span*.5f-.071f,floor+.597f,top,Casement,{96,114,120});
            }
            band(.5f*(start+end)-.5f*n*span,.5f*(start+end)+.5f*n*span,
                    .14f,floor+.491f,floor+.572f,trim);
        }else{
            int count=std::clamp(int(length/(van?2.85f:3.07f)+.57f),1,4);
            for(int i=0;i<count;++i){
                float shade=grain(key+533+side*61+i*191);
                bool small=(van&&((gable&&!front)||i==count/2)&&shade<.642f);
                float u=start+length*(i+.5f)/count;
                float span=std::min(.39f*length/count,small?.326f:.602f+shade*.221f);
                float base=small?floor+1.211f:floor+.837f;
                pane(u,span,base,top,2048|Casement|(int(shade*3.f)<<7),{101,117,120});
            }
        }
    }
    if(van&&family<.723f){
        float i=x*(grain(key+8)-.5f),j=y*(state-.5f);
        float summit=eave+rise*(1.f-std::abs(j)/y);
        prism(i,j,.16f,.128f,summit-.17f,summit+.125f,trim,skirt,true);
    }
    return;
}
