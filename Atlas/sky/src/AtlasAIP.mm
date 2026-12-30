// Read a user-requested full UK AIXM baseline directly in memory.
// No browsing, scraping, delta application or fallback chart.
#include "XCAirspace.hpp"
#include "AtlasGeodesy.hpp"
#include <CommonCrypto/CommonDigest.h>
#include <libxml/xmlreader.h>
#include <zlib.h>
#include <charconv>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <locale>

namespace skychart {
using std::string;
using std::string_view;
using std::vector;
constexpr time_t period=28*86400;
time_t cycle(time_t now){
    // 24 December 2026 is AIRAC day 20811 after the UTC epoch.
    constexpr time_t anchor=(20811%28)*86400;
    return now-((now-anchor)%period+period)%period;
}
static string ymd(time_t utc,bool display=false){
    tm t{};gmtime_r(&utc,&t);
    char s[28];
    if(display){
        const char* mon[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
        snprintf(s,sizeof s,"%d %s %04d",t.tm_mday,mon[t.tm_mon],1900+t.tm_year);
    }else strftime(s,sizeof s,"%Y%m%d",&t);
    return s;
}
NSString *dates(time_t start){
    return [NSString stringWithFormat:@"%s – %s UTC",ymd(start,true).c_str(),ymd(start+period-1,true).c_str()];
}
NSURL *fileURL(time_t start){
    return [NSURL URLWithString:[NSString stringWithFormat:
        @"https://nats-uk.ead-it.com/cms-nats/export/sites/default/en/Publications/digital-datasets/ICAO_AIP/EG_AIP_DS_%s_XML.zip",ymd(start).c_str()]];
}
namespace {
void require(bool pass,const char *what){
    if(!pass)throw std::runtime_error(what);
}
constexpr size_t zipMax=16u<<20,xmlMax=160u<<20;
struct Archive {
    const unsigned char *bytes;
    size_t end;
    Archive(NSData *data):bytes((const unsigned char*)data.bytes),end(data.length){
        require(end>22&&end<=zipMax,"Unexpected size for the UK AIP download.");
    }
    unsigned get(size_t i,int n=2)const{
        require(i<=end&&end-i>=n,"Incomplete archive.");
        unsigned x=0;for(int j=0;j<n;++j)x|=unsigned(bytes[i+j])<<(8*j);
        return x;
    }
    string_view name(size_t i,size_t n)const{
        require(i<=end&&n<=end-i,"Invalid archive entry.");
        return {(const char*)bytes+i,n};
    }
    // ZIP32 only. Never extract a path or invoke an external unzip process.
    string read(const string& key,size_t limit)const{
        size_t e=end-22;
        while(e>0&&end-e<=65557&&get(e,4)!=0x06054b50)--e;
        require(e&&get(e,4)==0x06054b50&&e+22+get(e+20)==end&&get(e+4,4)==0&&
                get(e+8)==get(e+10)&&get(e+10)<=40,"Unrecognised UK AIP archive.");
        size_t pos=get(e+16,4);
        require(pos+get(e+12,4)==e,"Invalid archive index.");
        string result;
        for(int i=0;i<get(e+10);++i){
            size_t p=pos;
            require(get(p,4)==0x02014b50,"Damaged archive index.");
            pos+=46+get(p+28)+get(p+30)+get(p+32);
            require(pos<=e,"Truncated archive index.");
            if(name(p+46,get(p+28))!=key)continue;
            require(result.empty(),"Ambiguous UK AIP edition.");
            size_t local=get(p+42,4);
            unsigned size=get(p+24,4),packed=get(p+20,4),method=get(p+10);
            require(get(local,4)==0x04034b50&&!(get(p+8)&1)&&get(local+6)==get(p+8)&&
                    method==get(local+8)&&name(local+30,get(local+26))==key,"UK AIP header mismatch.");
            size_t offset=local+30+get(local+26)+get(local+28);
            require(size>0&&size<=limit&&packed>0&&packed+offset<=get(e+16,4),"Invalid UK AIP file length.");
            if(method==0&&size==packed)result.assign(name(offset,size));
            else{
                require(method==8,"Unsupported UK AIP compression.");
                result.resize(size);
                z_stream z{};
                z.next_in=const_cast<Bytef*>(bytes+offset);z.avail_in=packed;
                z.next_out=(Bytef*)result.data();z.avail_out=size;
                require(inflateInit2(&z,-MAX_WBITS)==Z_OK,"Unable to open the UK AIP.");
                int rc=inflate(&z,Z_FINISH);inflateEnd(&z);
                require(rc==Z_STREAM_END&&z.total_out==size&&z.total_in==packed,"Incomplete UK AIP data.");
            }
            require(crc32(0,(const Bytef*)result.data(),size)==get(p+16,4),"UK AIP archive checksum failed.");
        }
        require(pos==e&&!result.empty(),"This is not the full UK AIP for the current UTC cycle.");
        return result;
    }
    string checked(time_t start)const{
        string base="EG_AIP_DS_FULL_"+ymd(start);
        auto check=read(base+".sha256",512),body=read(base+".xml",xmlMax);
        unsigned char sum[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(body.data(),CC_LONG(body.size()),sum);
        string hex;
        const char* d="0123456789abcdef";
        for(auto c:sum){hex+=d[c>>4];hex+=d[c&15];}
        require(check.substr(0,64)==hex&&check.find(base+".xml",64)!=string::npos,
                "The full UK AIP does not match its published checksum.");
        require(body.find("<!DOCTYPE")==string::npos&&body.find("<!ENTITY")==string::npos&&
                body.find('\0')==string::npos,"Invalid document in the UK AIP.");
        return body;
    }
};

using Node=xmlNodePtr;
bool is(Node e,const char *s){return e&&e->type==XML_ELEMENT_NODE&&xmlStrEqual(e->name,BAD_CAST s);}
Node first(Node parent){return parent?xmlFirstElementChild(parent):nullptr;}
Node next(Node e){return xmlNextElementSibling(e);}
Node get(Node e,const char *s){
    for(auto n=first(e);n;n=next(n))if(is(n,s))return n;
    return nullptr;
}
string attr(Node e,const char *key){
    if(!e)return {};
    auto p=xmlGetProp(e,BAD_CAST key);
    if(!p)return {};
    string value((const char*)p);xmlFree(p);return value;
}
string text(Node n){
    if(!n)return {};
    auto p=xmlNodeGetContent(n);
    if(!p)return {};
    string value((const char*)p);xmlFree(p);
    auto i=value.find_first_not_of(" \t\n\r");
    return i==string::npos?string():value.substr(i,value.find_last_not_of(" \t\n\r")-i+1);
}
string value(Node n,const char *key){return text(get(n,key));}
NSString *label(const string& s){
    auto r=[[NSString alloc]initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding];
    require(r&&r.length<=240,"Invalid airspace name.");
    return r;
}
double number(const string& s){
    std::istringstream in(s);in.imbue(std::locale::classic());
    double r;
    require((in>>r)&&in.eof()&&std::isfinite(r),"Invalid number in the UK AIP.");
    return r;
}
struct Limit {
    int ft;
    NSString *label;
    bool agl;
};
Limit limit(Node v,const char *key){
    auto el=get(v,key);auto unit=attr(el,"uom");
    auto ref=value(v,(string(key)+"Reference").c_str());
    double n=number(text(el));
    require(n>=0&&n<=120000&&std::floor(n)==n,"Invalid vertical limit.");
    if(unit=="FL"&&ref=="STD"&&n<=999)return {int(n)*100,[NSString stringWithFormat:@"FL %d",int(n)],false};
    require(unit=="FT"&&(ref=="MSL"||ref=="SFC"),"Unsupported vertical reference.");
    if(ref=="SFC"&&n==0)return {0,@"SFC",false};
    return {int(n),[NSString stringWithFormat:@"%d ft %@",int(n),ref=="MSL"?@"MSL":@"AGL"],ref=="SFC"};
}
using LL=ukgeo::Position;
using Path=vector<LL>;
void crs(Node n){
    auto s=attr(n,"srsName");
    require(s.empty()||s=="urn:ogc:def:crs:EPSG::4326","Unsupported coordinate system.");
}
LL point(Node p){
    auto n=get(p,"Point");crs(n);
    auto pos=get(n,"pos");crs(pos);
    std::istringstream in(text(pos));in.imbue(std::locale::classic());
    LL q;
    require((in>>q.lat>>q.lon)&&in.eof()&&q.lat>47&&q.lat<63&&q.lon>-16&&q.lon<8,"Invalid UK coordinate.");
    return q;
}
Path coordinates(Node s){
    Path pts;
    if(is(s,"GeodesicString")||is(s,"LineStringSegment")){
        for(auto p=first(s);p;p=next(p)){
            require(is(p,"pointProperty"),"Unknown geographic vertex.");
            auto q=point(p);
            if(pts.empty())pts.push_back(q);
            else ukgeo::segment(pts,pts.back(),q,is(s,"LineStringSegment"));
            require(pts.size()<30000,"Too many boundary points.");
        }
        require(pts.size()>=2,"Incomplete UK boundary.");
    }else{
        bool circle=is(s,"CircleByCenterPoint");
        require(circle||is(s,"ArcByCenterPoint"),"Unsupported curve in the UK AIP.");
        auto c=point(get(s,"pointProperty"));
        auto r=get(s,"radius");string unit=attr(r,"uom");
        double radius=number(text(r))*(unit=="[nmi_i]"?1852.:unit=="m"?1.:unit=="[ft_i]"?.3048:0.);
        auto angle=[&](const char *key){
            auto a=get(s,key);
            require(attr(a,"uom")=="deg","Unsupported bearing.");
            double x=number(text(a));
            require(std::abs(x)<=720,"Invalid bearing.");
            return x;
        };
        ukgeo::arc(pts,c,radius,circle?0:angle("startAngle"),circle?360:angle("endAngle"));
    }
    return pts;
}

struct Part {
    Path pts;
    string border;
    bool curved=false;
};
using BorderMap=std::unordered_map<string,Path>;
using Pieces=vector<Part>;
double gap(LL a,LL b){
    return 111320.*std::hypot(a.lat-b.lat,(a.lon-b.lon)*std::cos(a.lat*ukgeo::radians));
}
void appendCurve(Pieces& parts,Node c){
    crs(c);
    auto segments=get(c,"segments");
    require(segments&&first(segments),"Missing boundary curve.");
    for(auto s=first(segments);s;s=next(s)){
        parts.push_back({coordinates(s),{},is(s,"ArcByCenterPoint")||is(s,"CircleByCenterPoint")});
        require(parts.size()<=512,"Too many boundary segments.");
    }
}
Pieces boundary(Node volume){
    auto s=get(get(volume,"horizontalProjection"),"Surface");crs(s);
    auto patch=get(get(s,"patches"),"PolygonPatch");
    require(patch&&!next(patch)&&!get(patch,"interior"),"Unsupported compound airspace.");
    auto ring=get(get(patch,"exterior"),"Ring");
    Pieces parts;
    for(auto e=first(ring);e;e=next(e)){
        require(is(e,"curveMember"),"Invalid boundary.");
        auto ref=attr(e,"href");
        if(ref.empty())appendCurve(parts,get(e,"Curve"));
        else parts.push_back({{},ref});
    }
    require(!parts.empty()&&parts.size()<=512,"Empty or excessive boundary.");
    return parts;
}

// Use the explicitly published ends where a rounded centre/radius meets
// a precisely specified straight edge. Never bridge a missing border.
vector<NSPoint> polygon(Pieces& parts,const BorderMap& borders){
    for(size_t i=0;i<parts.size();++i)if(!parts[i].border.empty()){
        auto& part=parts[i];
        auto it=borders.find(part.border);
        require(it!=borders.end(),"Unresolved UK coastline.");
        const auto& line=it->second;
        // A reference may denote only part of a much longer named coastline.
        // Find the two joins on the actual segments. Never add the unused ends.
        auto& prev=parts[(i+parts.size()-1)%parts.size()].pts;
        auto& after=parts[(i+1)%parts.size()].pts;
        require(!prev.empty()&&!after.empty(),"Missing UK coastline endpoints.");
        auto nearest=[&](LL p){
            double c=std::cos(p.lat*ukgeo::radians),best=1e12,at=0;
            for(size_t k=1;k<line.size();++k){
                double x=(p.lon-line[k-1].lon)*c,y=p.lat-line[k-1].lat;
                double u=(line[k].lon-line[k-1].lon)*c,v=line[k].lat-line[k-1].lat;
                double t=std::clamp((x*u+y*v)/std::max(1.e-24,u*u+v*v),0.,1.);
                double gap=std::hypot(x-t*u,y-t*v)*111320.;
                if(gap<best){best=gap;at=k-1+t;}
            }
#ifdef ATLAS_AIP_AUDIT
            fprintf(stderr,"Coast join %.2f m at %.3f / %zu\n",best,at,line.size());
#endif
            require(best<500,"Coastline join too far from the published position.");
            return at;
        };
        double a=nearest(prev.back()),b=nearest(after.front());
        require(std::abs(b-a)>.00001,"Collapsed coastal boundary.");
        part.pts.push_back(prev.back());
        if(a<b){
            for(int j=int(std::floor(a))+1;j<b;++j)part.pts.push_back(line[j]);
        }else{
            for(int j=int(std::ceil(a))-1;j>b;--j)part.pts.push_back(line[j]);
        }
        part.pts.push_back(after.front());
    }
    for(size_t i=0;i<parts.size();++i){
        auto& a=parts[i];auto& b=parts[(i+1)%parts.size()];
        auto& left=a.pts.back();auto& right=b.pts.front();
        auto metres=gap(left,right);
#ifdef ATLAS_AIP_AUDIT
        if(metres>15)fprintf(stderr," join %.1f m (%.6f %.6f -> %.6f %.6f)\n",metres,left.lat,left.lon,right.lat,right.lon);
#endif
        require(metres<500,"A published boundary does not close.");
        if(a.curved)left=right;
        else if(b.curved||metres<2.)right=left;
    }
    vector<NSPoint> out;
    for(auto& seg:parts)for(auto p:seg.pts){
        NSPoint q;
        require(ukgeo::locate(p.lat,p.lon,q.x,q.y,true),"A UK AIP position is out of range.");
        if(out.empty()||std::hypot(q.x-out.back().x,q.y-out.back().y)>.01)out.push_back(q);
    }
    require(out.size()>=3&&out.size()<=40000,"Invalid UK polygon size.");
    if(std::hypot(out.front().x-out.back().x,out.front().y-out.back().y)<.1)out.back()=out.front();
    else out.push_back(out.front());
    return out;
}

void place(Volume& v){
    auto& points=v.fill.front();
    double l=1.e10,b=l,r=-l,t=r;
    for(auto p:points){
        l=std::min(l,p.x);r=std::max(r,p.x);
        b=std::min(b,p.y);t=std::max(t,p.y);
    }
    require(r>l+1&&t>b+1,"Collapsed UK polygon.");
    v.rect=NSMakeRect(l,b,r-l,t-b);
    // Keep labels inside concave outlines even along narrow coastal strips.
    double best=-1;
    for(int i=1;i<16;++i){
        double y=b+(t-b)*i/16.;
        vector<double> hits;
        auto a=points.back();
        for(auto p:points){
            if((p.y>y)!=(a.y>y))hits.push_back(p.x+(y-p.y)*(a.x-p.x)/(a.y-p.y));
            a=p;
        }
        std::sort(hits.begin(),hits.end());
        for(size_t k=1;k<hits.size();k+=2){
            double width=(hits[k]-hits[k-1])*(1.-.005*(i-8)*(i-8));
            if(width>best){best=width;v.label={(hits[k]+hits[k-1])*.5,y};}
        }
    }
    require(best>0&&v.contains(v.label),"Invalid UK area.");
    v.edges=v.fill;
}
struct Pending {Pieces outline;vector<Volume> layers;};
struct Reader {
    BorderMap borders;
    vector<Pending> entries;
    int counts[4]={};
    int controlled[3]={};
    size_t budget=0;
    string cycleDate;
    explicit Reader(time_t t):cycleDate(ymd(t)){}
    Node baseline(Node e,const char *slice){
        auto ts=get(e,"timeSlice"),s=get(ts,slice);
        require(s&&!next(ts)&&value(s,"interpretation")=="BASELINE","Expected a single UK AIP baseline.");
        auto period=get(get(s,"validTime"),"TimePeriod");
        auto date=value(period,"beginPosition");
        require(date.size()>=10&&date[4]=='-'&&date[7]=='-'&&
            date.substr(0,4)+date.substr(5,2)+date.substr(8,2)<=cycleDate&&
            value(period,"endPosition").empty(),"The file contains out-of-cycle features.");
        return s;
    }
    void border(Node e){
        auto s=baseline(e,"GeoBorderTimeSlice");
        Pieces parts;
        appendCurve(parts,get(get(s,"border"),"Curve"));
        require(parts.size()==1&&borders.size()<512,"Unsupported UK border.");
        auto key=attr(get(e,"identifier"),"codeSpace")+value(e,"identifier");
        require(borders.emplace(key,std::move(parts[0].pts)).second,"Duplicate UK border.");
    }
    void area(Node e){
        auto s=baseline(e,"AirspaceTimeSlice");
        string type=value(s,"type"),sub=value(s,"localType");
        string kind=type;
        int group;
        if(type=="CTA"||type=="CTR"||type=="TMA"){
            group=0;++controlled[type=="CTA"?0:type=="CTR"?1:2];
        }else if(type=="P"||type=="D"||(type=="R"&&sub.empty())){
            group=1;kind=type=="P"?"Prohibited":type=="D"?"Danger":"Restricted";
        }else if(type=="RAS"&&sub=="ATZ"){group=2;kind=sub;}
        else if(type=="OTHER:RMZ"||type=="OTHER:TMZ"||(type=="RAS"&&(sub=="RMZ"||sub=="TMZ"))){
            group=3;kind=type=="RAS"?sub:type.substr(6);
        }else return; // No UAS FRZ/RPZ, planning buffers or generic activity points.
        require(entries.size()<4096,"Too many UK AIP areas.");
        ++counts[group];
        auto component=get(s,"geometryComponent"),part=get(component,"AirspaceGeometryComponent");
        require(component&&!nextOfType(component,"geometryComponent")&&value(part,"operation")=="BASE",
                "Unsupported UK AIP geometry operation.");
        auto v=get(get(part,"theAirspaceVolume"),"AirspaceVolume");
        auto lower=limit(v,"lowerLimit"),upper=limit(v,"upperLimit");
        auto name=value(s,"name"),id=value(s,"designator");
#ifdef ATLAS_AIP_AUDIT
        if(name.empty())fprintf(stderr," Empty name %s\n",id.c_str());
#endif
        require(!name.empty()&&!id.empty()&&upper.ft>lower.ft,"Invalid UK AIP designation or limits.");
        if(group==1)name=id+"  "+name;
        auto flags=get(s,"activation")?@"Times not modelled":@"UK AIP";
        if(get(v,"minimumLimit")){
            auto minimum=limit(v,"minimumLimit");
            flags=[NSString stringWithFormat:@"Min %@",minimum.label];
            require(minimum.ft<=lower.ft,"Unrecognised minimum.");
        }
        auto& entry=entries.emplace_back();
        entry.outline=boundary(v);
        for(auto& p:entry.outline)budget+=p.pts.size();
        require(budget<=400000,"Excessive UK boundary data.");
        auto add=[&](Limit lo,Limit hi,const string& cls){
            require(lo.ft<hi.ft&&cls.size()<10,"Inconsistent UK AIP layer.");
            auto& layer=entry.layers.emplace_back(Volume{label(name),label(kind),label(cls),flags,
                lo.label,hi.label,group,lo.ft,hi.ft});
            layer.baseAGL=lo.agl;layer.topAGL=hi.agl;
        };
        // Only controlled airspace has vertical airspace classes. A TMZ may
        // overlap D, E and G without changing the designation itself.
        if(group==0){
            int edge=lower.ft;
            for(auto p=get(s,"class");p;p=nextOfType(p,"class")){
                auto c=get(p,"AirspaceLayerClass");auto cls=value(c,"classification");
                require(cls.size()==1&&cls[0]>='A'&&cls[0]<='E',"Unrecognised controlled airspace class.");
                auto h=get(get(c,"associatedLevels"),"AirspaceLayer");
                auto lo=h?limit(h,"lowerLimit"):lower,hi=h?limit(h,"upperLimit"):upper;
                require(lo.ft==edge&&hi.ft<=upper.ft,"Unmatched airspace class limits.");
                add(lo,hi,cls);edge=hi.ft;
            }
            require(edge==upper.ft,"Incomplete controlled airspace layers.");
        }else add(lower,upper,{});
    }
    static Node nextOfType(Node p,const char *key){
        for(p=next(p);p;p=next(p))if(is(p,key))return p;
        return nullptr;
    }
    void run(Atlas& data,const string& body){
        // Stream the whole signed-off baseline, expanding individual AIXM
        // features only. Do not load DTDs, resolve entities, or allow network I/O.
        using Doc=std::unique_ptr<xmlTextReader,decltype(&xmlFreeTextReader)>;
        Doc r(xmlReaderForMemory(body.data(),int(body.size()),nullptr,"UTF-8",
              XML_PARSE_NONET|XML_PARSE_NOBLANKS|XML_PARSE_NOERROR|XML_PARSE_NOWARNING|XML_PARSE_COMPACT),xmlFreeTextReader);
        require(bool(r),"Cannot open UK AIP XML.");
        int rc=xmlTextReaderRead(r.get());
        auto tag=[&](const char *s){return xmlStrEqual(xmlTextReaderConstLocalName(r.get()),BAD_CAST s);};
        require(rc==1&&tag("AIXMBasicMessage")&&xmlStrEqual(xmlTextReaderConstNamespaceUri(r.get()),
            BAD_CAST "http://www.aixm.aero/schema/5.1/message"),"Unrecognised UK AIP edition format.");
        while(rc==1){
            if(xmlTextReaderDepth(r.get())==2&&xmlTextReaderNodeType(r.get())==XML_READER_TYPE_ELEMENT){
                if(tag("GeoBorder")||tag("Airspace")){
                    auto e=xmlTextReaderExpand(r.get());
                    require(e&&e->ns&&xmlStrEqual(e->ns->href,BAD_CAST "http://www.aixm.aero/schema/5.1"),"Unexpected AIXM feature.");
                    if(is(e,"GeoBorder"))border(e);else area(e);
                }
                rc=xmlTextReaderNext(r.get());
            }else rc=xmlTextReaderRead(r.get());
        }
        require(rc==0,"Incomplete UK AIP XML.");
        require(controlled[0]>=300&&controlled[1]>=25&&controlled[2]>=25&&counts[1]>=200&&
                counts[2]>=100&&counts[3]>=20,"The UK edition appears incomplete. No replacement was made.");
        size_t points=0;
        for(auto& e:entries){
#ifdef ATLAS_AIP_AUDIT
            fprintf(stderr,"Area %s\n",e.layers.front().name.UTF8String);
#endif
            auto ring=polygon(e.outline,borders);
            for(auto& v:e.layers){
                require((points+=ring.size())<600000,"Excessive UK polygon data.");
                v.fill.push_back(ring);place(v);
                data.zones.push_back(std::move(v));
            }
        }
    }
};
} // namespace
Chart decode(NSData *archive,time_t asOf,NSString *__autoreleasing *reason){
    try{
        auto data=std::make_shared<Atlas>();data->effective=cycle(asOf);
        auto xml=Archive(archive).checked(data->effective);
        Reader(data->effective).run(*data,xml);
        if(reason)*reason=nil;
        return data;
    }catch(const std::exception& e){
        if(reason)*reason=[NSString stringWithUTF8String:e.what()];
        return {};
    }
}

static NSURL *location(){
#ifdef OPEN_SKY_ATLAS_PREVIEW
    if(auto root=NSProcessInfo.processInfo.environment[@"ATLAS_AIP_TEST_CACHE"])
        return [[NSURL fileURLWithPath:root] URLByAppendingPathComponent:@"OpenSkyAtlas/UK-AIP.zip"];
#endif
    auto base=[[NSFileManager.defaultManager URLsForDirectory:NSCachesDirectory inDomains:NSUserDomainMask] firstObject];
    return [base URLByAppendingPathComponent:@"OpenSkyAtlas/UK-AIP.zip" isDirectory:NO];
}
bool stored(){
    auto info=[NSFileManager.defaultManager attributesOfItemAtPath:location().path error:nil];
    return [info.fileType isEqualToString:NSFileTypeRegular];
}
Chart cached(){
    auto file=location();
    auto info=[NSFileManager.defaultManager attributesOfItemAtPath:file.path error:nil];
    if(!info||![info.fileType isEqualToString:NSFileTypeRegular]||info.fileSize>zipMax)return {};
    auto now=time(nullptr);
    NSData *bytes=[NSData dataWithContentsOfURL:file options:NSDataReadingMappedIfSafe error:nil];
    return decode(bytes,now,nullptr);
}
bool remember(NSData *archive,const Chart& data){
    if(!data||!data->current(time(nullptr)))return false;
    auto path=location();
    if(![NSFileManager.defaultManager createDirectoryAtURL:path.URLByDeletingLastPathComponent
          withIntermediateDirectories:YES attributes:@{NSFilePosixPermissions:@0700} error:nil])return false;
    return [archive writeToURL:path options:NSDataWritingAtomic error:nil];
}
void forget(){
    std::atomic_store(&localAtlas,Chart{});
    [NSFileManager.defaultManager removeItemAtURL:location() error:nil];
}
} // namespace skychart
