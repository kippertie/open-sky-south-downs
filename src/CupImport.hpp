// Regional SeeYou CUP support. Personal files stay local.
#pragma once
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <set>
namespace cup {
using instrument::Site;
using List=std::vector<Site>;
constexpr NSUInteger limit=4*1024*1024;
inline NSString* trim(NSString* str){
    return [str stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}
// Parse the first five columns, including quoted names containing commas or doubled quotes.
// Further columns, including free text, and the optional task list are not imported.
inline NSArray<NSString*>* fields(NSString *s){
    NSMutableArray *items=[NSMutableArray array];
    NSUInteger start=0;
    for(int col=0;col<5;col++){
        if(start>=s.length)return nil;
        bool quoted=false;
        NSUInteger i=start;
        for(;i<s.length;i++){
            auto c=[s characterAtIndex:i];
            if(c=='"')quoted=!quoted;
            if(!quoted&&c==',')break;
        }
        if(quoted)return nil;
        NSString* v=trim([s substringWithRange:NSMakeRange(start,i-start)]);
        if(v.length>=2&&[v hasPrefix:@"\""]&&[v hasSuffix:@"\""])
            v=[[v substringWithRange:NSMakeRange(1,v.length-2)] stringByReplacingOccurrencesOfString:@"\"\"" withString:@"\""];
        [items addObject:trim(v)];start=i+1;
    }
    return items;
}
inline bool coord(NSString *raw,bool lat,double& out){
    NSString *s=raw.uppercaseString;
    NSUInteger n=lat?2:3;
    if(s.length<n+3||s.length>n+12)return false;
    auto end=[s characterAtIndex:s.length-1];
    if(lat?(end!='N'&&end!='S'):(end!='E'&&end!='W'))return false;
    int degrees=0;double minutes=0.,factor=.1;
    for(NSUInteger i=0;i+1<s.length;i++){
        auto c=[s characterAtIndex:i];
        if(i==n+2){if(c!='.'||i+2==s.length)return false;continue;}
        if(c<'0'||c>'9')return false;
        if(i<n)degrees=degrees*10+c-'0';
        else if(i<n+2)minutes=minutes*10+(c-'0');
        else{minutes+=(c-'0')*factor;factor*=.1;}
    }
    if(minutes>=60.)return false;
    out=(degrees+minutes/60.)*((end=='S'||end=='W')?-1.:1.);
    return std::abs(out)<=(lat?90.:180.);
}
inline bool locate(const Land& land,double lat,double lon,double& x,double& y){
    if(!std::isfinite(lat+lon)||lat<50.5||lat>51.3||lon< -1.4||lon>.6)return false;
    x=12000;y=4500;
    for(int j=0;j<8;j++){
        auto p=simtrack::position(x,y);
        x+=70000*(lon-p.lon);y+=111200*(lat-p.lat);
    }
    return land.within(x,y);
}
inline List parse(NSData *data,const Land& land){
    List result;
    if(!data.length||data.length>limit)return result;
    NSString *input=[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    if(!input)input=[[NSString alloc] initWithData:data encoding:NSWindowsCP1252StringEncoding];
    std::set<std::string> seen;
    for(NSString *line in [input componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet]){
        if(!line.length||line.length>4096)continue;
        if([trim(line) hasPrefix:@"-----"])break;
        NSArray<NSString*> *v=fields(line);
        double lat,lon;
        if(!v||!coord(v[3],true,lat)||!coord(v[4],false,lon))continue;
        if(lat<50.5||lat>51.3||lon< -1.4||lon>.6)continue;
        double x,y;
        if(!locate(land,lat,lon,x,y))continue;
        NSString* code=v[1].uppercaseString,*name=v[0];
        if(!code.length||code.length>8||[code rangeOfCharacterFromSet:
            [[NSCharacterSet characterSetWithCharactersInString:@"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-"] invertedSet]].location!=NSNotFound)continue;
        if([name.uppercaseString hasPrefix:[code stringByAppendingString:@"-"]])name=trim([name substringFromIndex:code.length+1]);
        if(!name.length||[name lengthOfBytesUsingEncoding:NSUTF8StringEncoding]>=96||
           [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound||
           !seen.insert(code.UTF8String).second)continue;
        Site point{};point.x=x;point.y=y;
        strlcpy(point.name,name.UTF8String,sizeof(point.name));
        strlcpy(point.code,code.UTF8String,sizeof(point.code));
        result.push_back(point);
        if(result.size()>1000)return {};
    }
    return result;
}
inline NSData* encode(const List& points){
    NSMutableString *clean=[NSMutableString string];
    for(auto& p:points){
        auto pos=simtrack::position(p.x,p.y);
        auto format=[](double d,bool lat){
            long long total=llround(std::abs(d)*60000000.);
            return [NSString stringWithFormat:lat?@"%02lld%02lld.%06lld%c":@"%03lld%02lld.%06lld%c",
                total/60000000,total/1000000%60,total%1000000,lat?(d<0?'S':'N'):(d<0?'W':'E')];
        };
        NSString *name=[[NSString stringWithUTF8String:p.name] stringByReplacingOccurrencesOfString:@"\"" withString:@"\"\""];
        [clean appendFormat:@"\"%@\",%s,,%@,%@\n",name,p.code,format(pos.lat,true),format(pos.lon,false)];
    }
    return [clean dataUsingEncoding:NSUTF8StringEncoding];
}
// Fetch only the public BGA CUP over HTTPS. No location, track, task or
// account data accompanies either request. Persist only in-bounds points.
// A failed refresh leaves the last good revision and personal CUP intact.
inline NSString *const bgaKey=@"RegionalBGA1",*const revisionKey=@"RegionalRevision1",*const seenKey=@"RegionalDate1";
inline NSString *const update=@"SDRegionalPointsChanged";
inline List personal,bga,pending;
inline bool fetching=false,failed=false;
inline void install(const List& imported){
    using namespace instrument;
    personal=imported;
    sites.resize(baseCount);
    std::set<std::string> codes;
    for(const auto& p:sites)codes.insert(p.code);
    for(const auto* group:{&personal,&bga})
        for(const auto& p:*group)if(codes.insert(p.code).second)sites.push_back(p);
    siteCount=int(sites.size());
}
// AppKit owns the catalogue. The panel worker draws immutable snapshots.
// Never replace a list under an open setup menu or retarget by stale index.
inline bool publish(instrument::Controls& controls){
    if(pending.empty())return false;
    std::string chosen=instrument::sites[std::clamp(controls.target,0,instrument::siteCount-1)].code;
    bga.swap(pending);pending.clear();install(personal);
    controls.target=0;
    for(int i=0;i<instrument::siteCount;i++)if(chosen==instrument::sites[i].code)controls.target=i;
    return true;
}
inline NSString *revision(NSString *index){
    auto pattern=[NSRegularExpression regularExpressionWithPattern:@"href\\s*=\\s*['\"](bga[0-9]{4}[a-z]?\\.cup)['\"]" options:NSRegularExpressionCaseInsensitive error:nil];
    NSString *best=nil;
    for(NSTextCheckingResult *hit in [pattern matchesInString:index options:0 range:NSMakeRange(0,index.length)]){
        NSString *file=[index substringWithRange:[hit rangeAtIndex:1]];
        if(!best||[best caseInsensitiveCompare:file]==NSOrderedAscending)best=file;
    }
    return best;
}
inline void fetch(NSString *file,void (^done)(NSData*)){
    NSURLSessionConfiguration *cfg=NSURLSessionConfiguration.ephemeralSessionConfiguration;
    cfg.HTTPCookieStorage=nil;cfg.URLCredentialStorage=nil;cfg.URLCache=nil;
    cfg.timeoutIntervalForResource=14;cfg.timeoutIntervalForRequest=10;
    NSURLSession *session=[NSURLSession sessionWithConfiguration:cfg];
    auto url=[NSURL URLWithString:[@"https://soaringweb.org/TP/BGA/" stringByAppendingString:file]];
    auto job=[session dataTaskWithURL:url completionHandler:^(NSData *body, NSURLResponse *response, NSError *err){
        BOOL valid=!err&&[response isKindOfClass:NSHTTPURLResponse.class]&&
            ((NSHTTPURLResponse*)response).statusCode==200&&[response.URL.host isEqualToString:url.host]&&
            [response.URL.scheme isEqualToString:@"https"]&&body.length&&body.length<=limit;
        dispatch_async(dispatch_get_main_queue(),^{done(valid?body:nil);});
    }];
    [job resume];[session finishTasksAndInvalidate];
}
inline void refresh(const Land& land,bool force=false){
    if(fetching)return;
    NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
    if(!force&&!bga.empty()&&fabs(NSDate.date.timeIntervalSince1970-[prefs doubleForKey:seenKey])<30.*86400.)return;
    fetching=true;failed=false;
    // Only the bounds are needed. Never capture the scene or session.
    auto region=land.region;
    fetch(@"files.html",^(NSData *data){
        NSString *index=data?[[NSString alloc]initWithData:data encoding:NSISOLatin1StringEncoding]:nil;
        NSString *choice=index?revision(index):nil;
        if(!choice.length)choice=@"bga2026a.cup";
        fetch(choice,^(NSData *bytes){
            Land bounds;bounds.region=region;
            auto local=parse(bytes,bounds);
            fetching=false;
            failed=local.size()<(bounds.region?20:2);
            if(!failed){
                [prefs setObject:encode(local) forKey:bgaKey];
                [prefs setObject:[choice.stringByDeletingPathExtension uppercaseString] forKey:revisionKey];
                [prefs setDouble:NSDate.date.timeIntervalSince1970 forKey:seenKey];
                pending=std::move(local);
            }
            [NSNotificationCenter.defaultCenter postNotificationName:update object:nil];
        });
    });
}
inline NSString* report(){
    auto title=[NSUserDefaults.standardUserDefaults stringForKey:revisionKey]?:@"Regional list";
    if(fetching)return @"Checking for BGA turnpoints…";
    if(bga.empty())return failed?@"BGA unavailable · Retry when online":@"No BGA points yet";
    return [NSString stringWithFormat:@"%zu BGA  ·  %@%@",bga.size(),[title stringByReplacingOccurrencesOfString:@"BGA" withString:@""],failed?@"  ·  cached":@""];
}
inline NSString* const key=@"LocalTurnpointsCUP1";
inline void restore(const Land& land){
    bga=parse([NSUserDefaults.standardUserDefaults dataForKey:bgaKey],land);
    install(parse([NSUserDefaults.standardUserDefaults dataForKey:key],land));
}
inline bool choose(const Land& land){
    NSOpenPanel *picker=[NSOpenPanel openPanel];
    picker.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"cup"]];
    picker.message=@"Choose a SeeYou CUP waypoint file. Only points inside the scenery will appear.";
    picker.prompt=@"Read points";
    if([picker runModal]!=NSModalResponseOK)return false;
    NSNumber* size=nil;
    [picker.URL getResourceValue:&size forKey:NSURLFileSizeKey error:nil];
    NSData* data=(size&&size.unsignedLongLongValue<=limit)?[NSData dataWithContentsOfURL:picker.URL]:nil;
    List points=parse(data,land);
    NSAlert* note=[NSAlert new];
    if(points.empty()){
        note.messageText=@"No points imported";
        note.informativeText=@"Choose a CUP file under 4 MB with named, coded waypoints in the South Downs scenery. Your current points are unchanged.";
        [note runModal];return false;
    }
    note.messageText=[NSString stringWithFormat:@"Import %zu local turnpoints?",points.size()];
    note.informativeText=@"Replaces any previous import on this Mac. The app remembers the local points and keeps the current flight. Use only for simulation.";
    [note addButtonWithTitle:@"Import"];[note addButtonWithTitle:@"Cancel"];
    if([note runModal]!=NSAlertFirstButtonReturn)return false;
    [NSUserDefaults.standardUserDefaults setObject:encode(points) forKey:key];
    install(points);return true;
}
}
