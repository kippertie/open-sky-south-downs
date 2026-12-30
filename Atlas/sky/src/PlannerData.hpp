#pragma once
// Terrain, names and turnpoints use the same local grid as the flight.
// A planning aid for this simulator, for simulation use only.
#include "CupImport.hpp"
#include "Task.hpp"
#include "XCVisits.hpp"
#include "PlannerRelief.hpp"
namespace planning {
using instrument::Site;
using instrument::Task;
enum Type { town, hill, ridge, bga, personal, airfield };
struct Entry {Site p{}; Type type=town; int pop=0; double heading=-2.; int tier=0;};
inline NSString *name(const Site& p){return [NSString stringWithUTF8String:p.name];}
inline NSString *code(const Site& p){return [NSString stringWithUTF8String:p.code];}
inline NSString *kind(Type t){
    return @[@"Place",@"Landmark",@"Ridge",@"BGA",@"CUP",@"Airfield"][t];
}
inline NSString *const key=@"SoaringTask1";
inline NSArray* encode(const Task& task){
    NSMutableArray *out=[NSMutableArray array];
    for(const auto& p:task.points)[out addObject:@[name(p),code(p),@(p.x),@(p.y)]];
    return out;
}
inline Task decode(NSArray *rows,const Land& land){
    Task task;
    if(![rows isKindOfClass:NSArray.class]||rows.count>Task::capacity)return task;
    for(NSArray *row in rows){
        if(![row isKindOfClass:NSArray.class]||row.count!=4||
           ![row[0] isKindOfClass:NSString.class]||![row[1] isKindOfClass:NSString.class]||
           ![row[2] isKindOfClass:NSNumber.class]||![row[3] isKindOfClass:NSNumber.class])return {};
        Site p{};p.x=[row[2] doubleValue];p.y=[row[3] doubleValue];
        if(!land.within(p.x,p.y)||![row[0] length]||
           strlcpy(p.name,[row[0] UTF8String],sizeof p.name)>=sizeof p.name||
           strlcpy(p.code,[row[1] UTF8String],sizeof p.code)>=sizeof p.code)return {};
        task.points.push_back(p);
    }
    return task;
}
inline Task restore(const Land& land){return decode([NSUserDefaults.standardUserDefaults arrayForKey:key],land);}
inline void save(const Task& task){[NSUserDefaults.standardUserDefaults setObject:encode(task) forKey:key];}
inline std::vector<Entry> catalogue(const Land& land,NSString *path){
    std::vector<Entry> out;
    std::set<std::string> mine;
    for(auto& p:cup::personal)mine.insert(p.code);
    for(int i=0;i<instrument::siteCount;i++){
        const Site& p=instrument::sites[i];
        if(!land.within(p.x,p.y))continue;
        auto t=i<instrument::ridgeCount?ridge:i<instrument::baseCount?airfield:mine.count(p.code)?personal:bga;
        out.push_back({p,t,0});
    }
    if(!out.empty()&&!out.front().p.code[0]){
        strcpy(out.front().p.code,"R00");strcpy(out.front().p.name,"Chanctonbury Ring");
    }
    std::set<std::string> added;
    for(const auto& tour:xc::visits)for(size_t i=1;i<tour.points.size();i++){
        const auto& p=tour.points[i];
        if(land.within(p.x,p.y)&&added.insert(p.name).second)out.push_back({p,hill,0});
    }
    NSString* xcPath=[path.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"XC/Aerodromes.tsv"];
    NSString* clubs=xcPath?[NSString stringWithContentsOfFile:xcPath encoding:NSUTF8StringEncoding error:nil]:nil;
    for(NSString *line in [clubs componentsSeparatedByString:@"\n"]){
        NSArray<NSString*> *values=[line componentsSeparatedByString:@"\t"];
        if(values.count!=6||!values[2].length)continue;
        Site p{};p.x=values[0].doubleValue;p.y=values[1].doubleValue;
        if(!land.within(p.x,p.y)||strlcpy(p.name,values[2].UTF8String,sizeof p.name)>=sizeof p.name)continue;
        strlcpy(p.code,values[3].UTF8String,sizeof p.code);
        out.push_back({p,airfield,0,values[4].doubleValue,values[5].intValue});
    }
    NSString *input=path?[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil]:nil;
    for(NSString *line in [input componentsSeparatedByString:@"\n"]){
        if(!line.length||[line hasPrefix:@"#"])continue;
        NSArray<NSString*> *v=[line componentsSeparatedByString:@"\t"];
        if(v.count!=6||!v[1].length)continue;
        Site p{};
        if(!cup::locate(land,v[2].doubleValue,v[3].doubleValue,p.x,p.y))continue;
        if(strlcpy(p.name,v[1].UTF8String,sizeof p.name)>=sizeof p.name)continue;
        strlcpy(p.code,v[5].UTF8String,sizeof p.code);
        out.push_back({p,[v[4] hasPrefix:@"PPL"]?town:hill,v[0].intValue});
    }
    return out;
}
inline bool show(const Entry& e,int filter){
    return !filter||(filter==1?(e.type==bga||e.type==personal):e.type==town||e.type==hill||e.type==ridge||e.type==airfield);
}
inline std::vector<int> search(const std::vector<Entry>& list,NSString *query,int filter){
    NSString* q=cup::trim(query);
    std::vector<std::pair<int,int>> hits;
    if(!q.length)return {};
    for(size_t i=0;i<list.size();i++){
        const auto& e=list[i];if(!show(e,filter))continue;
        auto n=name(e.p),c=code(e.p);
        auto match=[&](NSString *s){
            return [s rangeOfString:q options:NSCaseInsensitiveSearch|NSDiacriticInsensitiveSearch];
        };
        NSRange a=match(n),b=match(c);
        if(a.location==NSNotFound&&b.location==NSNotFound)continue;
        int score=b.length==c.length&&b.length?0:a.length==n.length?1:a.location==0?2:b.location==0?3:4;
        hits.emplace_back(score,int(i));
    }
    std::sort(hits.begin(),hits.end());
    std::vector<int> out;for(auto h:hits)out.push_back(h.second);
    return out;
}
inline NSColor *rgb(int c,double alpha=1.){
    return [NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:alpha];
}
inline void label(NSString *text,NSPoint at,double size,NSColor *ink,bool centred=false,CGFloat weight=NSFontWeightMedium){
    auto font=[NSFont systemFontOfSize:size weight:weight];
    NSDictionary *attr=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink};
    if(centred)at.x-=[text sizeWithAttributes:attr].width*.5;
    [text drawAtPoint:at withAttributes:attr];
}
inline void stroke(NSPoint a,NSPoint b,NSColor *c,double w){
    NSBezierPath *p=[NSBezierPath bezierPath];[p moveToPoint:a];[p lineToPoint:b];
    [c setStroke];p.lineWidth=w;[p stroke];
}
inline void dot(NSPoint p,double r,NSColor *c){
    [c setFill];[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x-r,p.y-r,r*2,r*2)] fill];
}
}
