#pragma once

namespace activity::birds {

constexpr Paint chalk{241,237,221},ivory{244,239,226},soot{34,40,47},burnt{132,89,54},ochre{190,139,75};
constexpr Paint rust{178,89,49},green{38,96,69},plumeBlack{29,36,42};

enum class Form : uint8_t { Needle, Waterfowl, Striker, Round, Game, Diver, Dart };

inline Form form(Species role){
    switch(role){
    case Heron:case Egret:case Curlew:case Oystercatcher:return Form::Needle;
    case Swan:case Greylag:case Mallard:case Pinkfoot:case Brent:return Form::Waterfowl;
    case Kite:case Buzzard:case Kestrel:case Osprey:case Peregrine:case Eagle:case MarshHarrier:case HenHarrier:return Form::Striker;
    case Pheasant:case Grouse:return Form::Game;
    case Puffin:case Guillemot:case Cormorant:return Form::Diver;
    case Swift:case Martin:case Swallow:case Kingfisher:case Tern:return Form::Dart;
    default:return Form::Round;
    }
}

inline uint32_t gene(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return x;
}
inline double unit(uint32_t key){return double(gene(key))*(1./4294967296.);}
inline double centred(uint32_t key){return 2.*unit(key)-1.;}

struct Appearance {
    bool female,young,nonBreeding;
    double tone,pattern;
    unsigned ordinal;
};
inline Appearance appearance(Species role,uint32_t seed,unsigned ordinal){
    bool winter=ordinal<96||ordinal>263;
    double youth=role==Swan||role==Mallard||role==Pheasant||role==Eagle?.22:.17;
    if(ordinal>189&&ordinal<293)youth+=.085;
    return {unit(seed+991u)<.5,unit(seed+705u)<youth,winter,centred(seed+563u),unit(seed+818u),ordinal};
}
inline double physique(Species role,Appearance a) {
    double span=1.+.040*a.tone;
    if(role==Peregrine||role==Eagle||role==MarshHarrier||role==HenHarrier||role==Osprey)
        span*=a.female?1.073:.952;
    if(role==Pheasant||role==Grouse||role==Mallard||role==Swan)span*=a.female?.962:1.037;
    return span;
}

inline Morph plumageOf(Species role,Appearance a){
    Morph m=anatomy[role];
    const double shadeBy=1.+.11*a.tone;
    m.top=shade(m.top,shadeBy);m.belly=shade(m.belly,1.+.075*a.tone);
    if(a.young){
        m.breast*=.96;m.head*=.955;
        m.top=blend(m.top,{144,125,105},.17);
        m.primary=blend(m.primary,{86,75,66},.13);
    }
    switch(role){
    case Heron:
        if(a.young)m.nape={104,116,127};
        break;
    case Egret:
        if(a.young)m.feet={174,162,91};
        else if(!a.nonBreeding)m.beak=blend(m.beak,{60,65,69},.17);
        break;
    case Swan:
        if(a.young){
            m.top={147,137,123};m.belly={184,172,154};m.nape={149,141,128};
            m.beak={103,107,112};m.primary={115,108,97};m.mark={190,182,161};
        }
        break;
    case Greylag:
        if(a.young)m.beak={136,110,88};
        break;
    case Mallard:
        if(a.female||a.young){
            m.nape={151,113,75};m.beak={174,127,53};m.belly={168,135,94};
            m.top={133,97,62};m.primary={79,65,57};
        }else if(a.ordinal>192&&a.ordinal<243){
            m.nape=blend(m.nape,{143,112,82},.69);m.top=blend(m.top,{125,92,69},.58);
        }
        break;
    case Osprey:
        if(a.young){m.top=blend(m.top,burnt,.32);m.mark={191,170,135};}
        break;
    case Lapwing:
        if(a.young||a.nonBreeding)m.nape=blend(m.nape,ochre,.40);
        break;
    case Pheasant:
        if(a.female||a.young){
            m.nape={153,112,77};m.top={160,115,75};m.belly={185,144,98};
            m.primary={83,68,58};m.tail*=.72;m.neck*=.91;
        }else m.nape=blend(m.nape,{42,61,118},.35+.24*a.pattern);
        break;
    case Peregrine:
        if(a.young){m.top={106,79,61};m.mark={134,98,67};m.belly={215,184,145};}
        break;
    case Eagle:
        if(a.young){m.top=shade(m.top,1.12);m.mark=ivory;}
        break;
    case MarshHarrier:
        if(a.female||a.young){m.mark={140,95,57};m.top={76,53,41};m.belly={106,70,44};}
        break;
    case HenHarrier:
        if(a.female||a.young){
            m.nape={168,124,83};m.top={129,91,61};m.primary={68,52,43};
            m.belly={210,176,130};m.mark={240,227,195};
        }
        break;
    case Puffin:
        if(a.nonBreeding||a.young){m.bill*=.78;m.beak={177,93,65};m.mark={152,145,137};}
        break;
    case Guillemot:
        if(a.nonBreeding)m.nape={116,100,86};
        break;
    case Cormorant:
        if(a.young){m.belly={193,180,147};m.top={101,89,72};}
        break;
    case Grouse:
        if(a.female||a.young){m.top={144,101,61};m.belly={162,115,72};}
        break;
    case Kingfisher:
        if(a.young){m.top=shade(m.top,.82);m.belly=shade(m.belly,.80);}
        break;
    default:break;
    }
    return m;
}

inline double bars(double along,double across,double rate,double offset){
    return ease((std::cos(turn*(rate*along+.46*across*across+offset))-.16)*2.3);
}
inline Paint wingPaint(Species role,const Morph& m,Appearance a,double span,double chord,bool top){
    Paint c=top?m.top:m.belly;
    const double edge=ease((span-.72)*4.5+.14*chord);
    double b=bars(chord,span,(role==Grouse||role==Pheasant)?7.:4.,a.pattern*.32);
    switch(role){
    case Heron:return blend(c,m.primary,ease((.28*span+.88*chord-.53)*8.)*.92);
    case Egret:case Swan:return blend(c,m.primary,.27*edge+.12*chord);
    case Greylag:return blend(blend(c,m.mark,.77*ease((span-.12)*6.)*(1.-ease((chord-.48)*5.))),m.primary,std::max(edge,ease((chord-.61)*4.)));
    case Mallard:{
        if(top&&span>.27&&span<.78&&chord>.48){
            const bool rail=chord<.58||chord>.88;
            return rail?ivory:m.mark;
        }
        return blend(c,m.primary,.34+.57*edge);
    }
    case Osprey:{
        double elbow=ease((span-.32)*8.)*(1.-ease((span-.67)*10.))*(1.-ease((chord-.35)*4.));
        return top?blend(c,ochre,a.young?.29*b:.10*b):
                   blend(c,m.primary,std::max(.91*elbow,std::max(.88*edge,.40*b*chord)));
    }
    case Lapwing:return blend(c,top?m.primary:soot,top?.43*edge:ease((span-.41)*4.)*.92);
    case Curlew:return blend(c,m.primary,.22*b+.47*edge);
    case Swift:return blend(c,m.primary,.44+.42*edge);
    case Martin:return blend(c,m.primary,top?.26+.67*edge:.42+.48*edge);
    case Jackdaw:case Rook:return blend(c,m.primary,.22+.67*edge);
    case Magpie:
        if(!top&&span<.45)return c;
        if(span>.44&&span<.86&&chord>.16)return m.mark;
        return blend(m.top,m.primary,.34+.42*edge);
    case Pheasant:case Grouse:return blend(c,m.primary,.15+.34*b+.22*edge);
    case Tern:return blend(c,m.primary,.71*edge+.17*chord);
    case Peregrine:return blend(c,m.primary,top?.48*edge:.55*b+.36*edge);
    case Eagle:
        if(a.young&&span>.34&&span<.72)return blend(c,m.mark,.80*ease((chord-.15)*4.));
        return blend(c,m.primary,.37*edge+.20*b);
    case MarshHarrier:
        return blend(blend(c,m.mark,.89*ease((span-.22)*9.)*(1.-ease((span-.72)*8.))),m.primary,.86*edge);
    case HenHarrier:
        return blend(c,m.primary,.80*edge+((a.young||a.female)?.16*b:0.));
    case Puffin:case Guillemot:return blend(c,m.primary,top?.53+.38*edge:.22+.6*edge);
    case Cormorant:return blend(c,m.primary,.43*edge+.15*b);
    case Kittiwake:{
        double dip=ease((span-.71)*12.);
        if(a.young)dip=std::max(dip,.89*ease((span-.36)*11.)*(1.-ease((span-.68)*12.))*ease((.58-chord)*7.));
        return blend(c,m.primary,dip);
    }
    case Kingfisher:return blend(c,m.primary,.47+.44*edge);
    case Goldfinch:
        if(span>.29&&span<.73&&chord>.23&&chord<.76)return m.mark;
        return blend(c,m.primary,.80+.18*edge);
    case Jay:
        if(top&&span>.27&&span<.59&&chord<.66)return blend(m.mark,m.primary,.66*b);
        if(span>.45&&span<.70&&chord>.44)return ivory;
        return blend(c,m.primary,.55+.42*edge);
    default:return blend(c,m.primary,.78*edge);
    }
}

inline Paint bodyPaint(Species role,const Morph& m,Appearance a,double along,double z,double side,double feather){
    Paint c=blend(m.belly,m.top,ease((z+.28)*1.27));
    bool flank=std::abs(side)>.63;
    if((role==Martin||role==Curlew||role==Jay||role==HenHarrier)&&along<.32&&z>.04)
        c=blend(c,m.mark,ease((.32-along)*12.));
    if(role==Peregrine&&z<.15)c=blend(c,m.primary,.48*feather);
    if(role==Pheasant||role==Grouse||(role==Mallard&&(a.female||a.young)))
        c=blend(c,flank?ochre:m.primary,.16+.34*feather);
    if(role==Mallard&&!a.female&&!a.young&&z<.42&&along>.50)c=blend(c,{120,55,38},ease((along-.50)*5.));
    if(role==Lapwing&&along>.55&&z<.23)c=blend(c,soot,ease((along-.55)*7.));
    if((role==Osprey||role==Curlew||role==Heron||role==Guillemot)&&flank&&along>.5)
        c=blend(c,m.primary,feather*(role==Guillemot?.27:.17));
    if(role==Kingfisher&&z>.34)c=blend(c,m.mark,ease((z-.34)*2.1));
    if(role==Magpie&&flank&&along>.22&&along<.76)c=blend(c,ivory,.88);
    return c;
}

inline Paint headPaint(Species role,const Morph& m,Appearance a,double along,double z,double lateral){
    const double side=std::abs(lateral);
    switch(role){
    case Heron:if(!a.young&&z>.09&&z<.66&&side>.60)return soot;break;
    case Lapwing:if(z<.035)return ivory;if(z>.54)return soot;break;
    case Osprey:if(z>-.08&&z<.44&&side>.65)return m.primary;break;
    case Peregrine:if(z<.11&&!(along>.55&&side>.64))return ivory;break;
    case Tern:if(z<.10||(a.nonBreeding&&along>.48))return ivory;break;
    case Puffin:if(side>.50&&z<.51&&along>.22)return m.mark;break;
    case Guillemot:
        if((a.nonBreeding&&side>.42&&z<.23)||(a.pattern>.85&&side>.87&&std::abs(z-.17)<.27))return ivory;
        break;
    case Kittiwake:
        if((a.nonBreeding||a.young)&&z>-.18&&z<.38&&along<.44&&side>.67)return m.primary;
        break;
    case Pheasant:if(!a.female&&!a.young&&along>.41&&side>.61&&z>-.43)return Paint{190,52,37};break;
    case Cormorant:
        if(along>.57&&z<.10)return Paint{200,146,43};
        if(!a.nonBreeding&&side>.48&&z<.24&&along<.53)return ivory;
        break;
    case Kingfisher:
        if(side>.64&&along>.27&&z<.37)return along<.64?ivory:m.belly;
        return blend(m.nape,m.mark,.26+.23*bars(along,z,4.,a.pattern));
    case Goldfinch:
        if(along>.43&&!a.young)return Paint{196,57,49};
        if(z>.30||along<.23)return a.young?m.top:soot;
        return a.young?m.top:ivory;
    case Jay:if(z<-.06&&along>.47&&side>.63)return soot;break;
    default:break;
    }
    return blend(m.nape,m.belly,.36*(1.-ease((z+.65)*1.2)));
}

} // namespace activity::birds
