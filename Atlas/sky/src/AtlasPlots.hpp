#pragma once
// A local view on eight sorted lists of anonymous ground details.
// Record coordinates are in decimetres measured from the 30 m apron.
struct PlotInfo {
    struct Mark {
        uint16_t x,y,angle;
        uint8_t length,surface;
        float angleRad()const{return .0001745329252f*angle;}
        float half()const{return .05f*(surface&63);}
        float run()const{return .1f*length;}
        int material()const{return surface>>6;}
    };
    static_assert(sizeof(Mark)==8);
    const uint8_t* data=nullptr;
    uint16_t drives=0,doors=0,gates=0,trees=0;
    uint16_t stones=0,walls=0,kiosks=0,boxes=0;
    int residential()const{return drives+doors+gates+trees;}
    int total()const{return residential()+stones+walls+kiosks+boxes;}
    Mark operator[](int i)const{
        Mark s;std::memcpy(&s,data+8*i,8);return s;
    }
    int first(int from,int to,int x)const{
        while(from<to){
            int i=(from+to)/2;
            if((*this)[i].x<x)from=i+1;else to=i;
        }
        return from;
    }
    template<class Visitor>
    void within(int begin,int count,float x,float y,float pad,Visitor visit)const{
        if(!count)return;
        int l=int((x+30.f-pad)*10.f)-1,r=int((x+30.f+pad)*10.f)+1;
        int b=int((y+30.f-pad)*10.f)-1,t=int((y+30.f+pad)*10.f)+1;
        for(int i=first(begin,begin+count,l);i<begin+count;++i){
            auto v=(*this)[i];
            if(v.x>r)break;
            if(v.y>=b&&v.y<=t)visit(v);
        }
    }
};

