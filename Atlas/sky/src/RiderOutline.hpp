// Once a bike is a few dozen pixels long, spend faces on the fork rake,
// open wheels, stepped seat, panniers and silhouette of the bent limbs.
inline void Pair::outline(){
    V front=wheel(1),rear=wheel(-1);
    V bar{a.gripX,0,a.gripZ},saddle{a.saddleX,0,a.saddleZ};
    if(cycle){
        pedalFrame();
    }else{
        double z=saddle.z;
        const bool sport=type==Sports;
        double lift=sport?.132:type==Classic?0.:.05;
        V pivot{-.159,0,.387},stem{ax-.234,0.,scoot?.774:.944};
        link(front,stem,.062,rim);
        link(stem,bar,.044,hub);
        link(rear,pivot,.078,hub);
        link({-.817,-.182,.388},{-.199,-.132,.25},.071,rim);
        link({-.797,0.,z+lift-.062},saddle-V{0,0,.087},.112,body,paint);
        link({-.736,0.,z+lift+.042},saddle,.07,tyre,blacktop);
        double end=scoot?.679:.764;
        if(scoot){
            mould({{-.769,z-.095,.092,.063},{-.397,.569,.209,.201},
                     {-.109,.53,.177,.247},{-.026,.378,.149,.117}},body,paint,5);
            link(pivot-V{0,0,.111},{.383,0,.292},.086,bump,blacktop);
            link({.289,0,.326},{.53,0,.804},.202,body,paint);
        }else{
            mould({{-.344,.608,.124,.137},{-.173,.531,.176,.249},
                   {.113,.539,.207,.303},{.297,.676,.154,.177}},hub,steel,5);
            mould({{-.099,.796,.13,.081},{.195,.889,.214,.155},{.408,.878,.134,.094}},body,paint,5);
        }
        if(bagged||sport||scoot){
            double z=scoot?.808:sport?.874:.955;
            link({.215,0,z-.149},{end,0,z},.16,body,paint);
            link({end-.108,0.,z},{end-.274,0.,z+(bagged?.35:.162)},.094,glazing,glass);
            if(sport)link({.149,0,.343},{.516,0,.864},.167,body,paint);
        }else link(stem,stem+V{.153,0.,-.04},.102,pale,lens);
        if(bagged)box({-.594,0,z-.13},{.205,.376,.166},type==Adventure?rim:body,paint);
        if(type==Tourer||type==Courier)link({-.657,0.,z-.025},{-.78,0.,z+.209},.094,hub);
        if(type==Tourer||type==Courier)box({-.759,0.,z+.299},{.197,.226,.143},
            type==Courier?body:lining,blacktop,true);
        for(double s:{-1.,1.}){
            link(bar,grip(s),.022,hub);
            link(grip(s),grip(s)+V{.095,.062*s,.164},.021,lining,blacktop);
        }
        box({-.835,0,z+lift-.014},{.026,.099,.035},cherry,lens);
    }
}
