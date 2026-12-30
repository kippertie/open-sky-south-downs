#pragma once
#include "GrobDialGeometry.hpp"
#include <charconv>
#include <string_view>

namespace grobdials::detail {
// Single-stroke, condensed instrument lettering. Each pair is an x,z
// grid position on a nine-unit cap height, with coordinates running upward.
struct Glyph {
    std::string_view path;
    double width=6.;
};
inline Glyph glyph(char ch){
    switch(ch){
        case '0':return {"1040516267685949190807020110"};
        case '1':return {"173930|1050"};
        case '2':return {"07182949586765540060"};
        case '3':return {"081829495867665535|5564625140100102"};
        case '4':return {"50590363"};
        case '5':return {"69191535455464625140100102"};
        case '6':return {"68594929180705020110405162635445251503"};
        case '7':return {"096920"};
        case '8':return {"2516070819294959686756455463625140100102031425|2545"};
        case '9':return {"0120405162646768594919180706051525455466"};
        case 'A':return {"003960|1444"};
        case 'B':return {"000949685505|5565624000"};
        case 'C':return {"675849291807020110405162"};
        case 'D':return {"0009394958676261403000"};
        case 'E':return {"69090060|0545"};
        case 'F':return {"000969|0545"};
        case 'G':return {"6758492918070201104051626434"};
        case 'H':return {"0009|6069|0565"};
        case 'I':return {"0939|1910|0030",3};
        case 'J':return {"6962402002"};
        case 'K':return {"0009|0469|2660"};
        case 'L':return {"090060"};
        case 'M':return {"0009346960"};
        case 'N':return {"00096069"};
        case 'O':return {"1040516267685949190807020110"};
        case 'P':return {"00094967564505"};
        case 'Q':return {"1040516267685949190807020110|4260"};
        case 'R':return {"00094967564505|3460"};
        case 'S':return {"675849291807061525455464625140200100"};
        case 'T':return {"0969|3930"};
        case 'U':return {"0902011040516269"};
        case 'V':return {"093069"};
        case 'W':return {"0910356079",7};
        case 'X':return {"0069|0960"};
        case 'Y':return {"093569|3530"};
        case 'Z':return {"09690060"};
        case '-':return {"1545",5};
        case '+':return {"0555|2723",5};
        case '/':return {"0059",5};
        case '.':return {"0010",1};
        case ':':return {"0212|0616",1};
        case '^':return {"070819394847361607",4}; // Degree symbol.
        default:return {{},3};
    }
}
inline void lettering(Mesh& m,Point centre,std::string_view text,double height,Vec3 colour=ink,
                      double depth=inkDepth,double angle=0.,double width=1.,double stroke=.135){
    const double scale=height/9.,spacing=1.8;
    double letters=-spacing;
    for(char ch:text)letters+=glyph(ch).width+spacing;
    double x=-.5*letters;
    const Rotation rotate(angle);
    for(char ch:text){
        Glyph g=glyph(ch);
        for(size_t j=0;j<g.path.size();){
            std::array<Point,24> p;
            size_t n=0;
            while(j<g.path.size()&&g.path[j]!='|'){
                p[n++]={double(g.path[j]-'0'),double(g.path[j+1]-'0')};
                j+=2;
            }
            if(j<g.path.size())++j;
            const bool closed=(p[0]-p[n-1]).length()<.001;
            auto shoulder=[&](size_t i){
                const size_t l=i?i-1:closed?n-2:i;
                const size_t r=i+1<n?i+1:closed?1:i;
                const Point a=(p[i]-p[l]).perp(),b=(p[r]-p[i]).perp();
                const Point in=a.length()>.001?a*(1./a.length()):b*(1./b.length());
                const Point out=b.length()>.001?b*(1./b.length()):in;
                const Point join=in+out;
                // Limit very acute miter joins to the width of the stem.
                return join*(stroke*4.5/std::max(.7,join.dot(in)));
            };
            auto at=[&](Point p){return centre+rotate(Point{(p.x+x)*width,p.z-4.5}*scale);};
            Point a=shoulder(0);
            for(size_t i=1;i<n;++i){
                const Point b=shoulder(i);
                flatQuad(m,at(p[i-1]-a),at(p[i]-b),at(p[i]+b),at(p[i-1]+a),depth,colour);
                a=b;
            }
        }
        x+=g.width+spacing;
    }
}
inline void numeral(Mesh& m,Point centre,int number,double height,Vec3 colour=ink,
                    double depth=inkDepth,double angle=0.,double width=1.){
    char digits[12];
    const auto result=std::to_chars(digits,digits+sizeof(digits),number);
    lettering(m,centre,{digits,size_t(result.ptr-digits)},height,colour,depth,angle,width);
}
}
