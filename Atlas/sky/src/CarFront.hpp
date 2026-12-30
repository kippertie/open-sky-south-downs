// The size and position of the cooling inlets change with the
// architecture. Keep the lower mouth, lights and registration aligned.
void frontTrim(){
    const Design face=a.cut.face;
    bool fast=swift&&!a.has(Open),ev=a.has(Electric);
    bool upright=face==Design::Square||face==Design::Work||face==Design::Carrier;
    bool deep=face==Design::Vee;
    bool split=face==Design::Split;
    bool blank=face==Design::Stream||face==Design::Visor||ev;
    bool whole=face==Design::Swept||face==Design::Pebble;
    bool line=face==Design::Slot;
    P satin{124,136,140},dark{48,54,56};
    double z=.455;
    if(a.fascia==0){
        classicFront();
        platePanel(1.,a.has(Forward)?.296:retro?.392:swift?.36:.284);
        return;
    }
    // The upper mask relates the headlamp mounts to the cooling aperture.
    switch(face){
        case Design::Split:
            scoop(.424,.479,.583,.961,.071,-.009,satin,17,true);
            if(fine()){
                moulding(1.,-.018,.018,.576,.966,.028,rail,steel,1);
                moulding(1.,-.042,.042,.944,.986,.032,tin,steel,1);
            }
            optics(1.,.472,.653,.946,.724,.952,1.202,.089,.014);
            z=.431;break;
        case Design::Slot:
            if(!ev){
                moulding(1.,-.612,.612,.744,.946,.011,vent,blacktop,7);
                if(fine()){
                    moulding(1.,-.524,.524,.831,.854,.018,a.has(Fast)?red:tin,steel,7);
                    moulding(1.,-.547,.547,.726,.749,.022,dark,steel,7);
                }
            }
            optics(1.,.453,.699,.948,.673,.953,1.174,.131,.029);
            z=bus?.316:.446;break;
        case Design::Shield:
            scoop(.369,.524,.526,.949,.075,.028,satin,15,true);
            optics(1.,.496,.709,.957,.691,.919,1.182,.114,.012);
            z=.401;break;
        case Design::Swept:
            scoop(.378,.495,.414,.829,.097,-.042,rail,4);
            optics(1.,.533,.623,.744,.676,.969,1.223,.114,.052);
            z=.393;break;
        case Design::Pebble:
            scoop(.531,.469,.16,.591,.108,-.029,dark,3);
            optics(1.,.434,.648,.814,.573,.947,1.105,.162,.071);
            z=.32;break;
        case Design::Square:
            scoop(.391,.418,.497,.923,.012,-.002,satin,12,true);
            optics(1.,.424,.541,.942,.575,.92,1.064,.029);
            if(fine())for(double s:{1.,-1.})
                moulding(1.,s*.83,s*.972,.589,.898,.043,P{208,131,56},lens,2);
            z=.348;break;
        case Design::Vee:
            scoop(.331,.569,.334,.952,.086,.029,seal,4);
            for(double s:{1.,-1.}){
                inset(1.,s*.295,s*.369,.392,.443,s*.524,s*.584,.966,.962,.025,satin,steel,2);
                if(fine()){
                    inset(1.,s*.531,s*.642,.41,.364,s*.665,s*.886,.744,.725,.014,soot,blacktop,3,2);
                    moulding(1.,s*.582,s*.751,.521,.649,.026,slate,glass,3);
                    moulding(1.,s*.62,s*.727,.584,.619,.038,tin,lens,2);
                }
            }
            optics(1.,.537,.844,.913,.789,.956,1.216,.091,.041);
            z=.413;break;
        case Design::Work:
            scoop(.51,.53,.289,.877,.058,.018,coal,4);
            if(fine())moulding(1.,-.529,.529,.696,.767,.029,retro?tin:bump,steel,7);
            optics(1.,.531,.55,.88,.558,.937,1.153,.126,.031);
            z=.351;break;
        case Design::Carrier:
            scoop(.496,.41,.198,.683,.097,-.01,dark,5);
            optics(1.,.407,.727,.879,.644,.973,1.194,.134,.03);
            z=.358;break;
        case Design::Slit:
            scoop(.481,.548,.407,.934,.058,-.007,rubber,5);
            optics(1.,.539,.743,.905,.739,.937,1.189,.078,.036);
            z=.503;break;
        case Design::Visor:
            moulding(1.,-.627,.627,.71,.914,.011,seal,glass,8);
            optics(1.,.419,.71,.916,.698,.958,1.174,.123,.061);
            z=.384;break;
        default:
            optics(1.,.474,.657,.883,.637,.941,1.201,.133,.04);
            z=.424;
    }
    // Separate lower inlet and corner treatments. The breadth of the
    // painted part of the bumper reads more strongly than fine grille bars.
    if(face!=Design::Carrier&&face!=Design::Pebble){
        if(line) scoop(fast?.87:.803,fast?.758:.664,.129,fast?.565:.497,.047,.015,vent,fast?3:2);
        else if(deep)scoop(.634,.533,.114,.247,.042,.022,bump,1);
        else if(blank)scoop(.683,.575,.132,.339,.036,.019,vent,1);
        else if(split)scoop(.495,.351,.147,.383,.026,.011,vent,1);
        else if(whole)scoop(.481,.393,.163,.316,.041,-.028,vent,1);
        else if(upright)scoop(.493,.467,.114,.229,.041,.0,bump,0);
        else scoop(fast?.616:.531,.437,.139,.318,.041,.026,vent,1);
    }
    if(fine()){
        for(double s:{1.,-1.}){
            if(split||fast||blank||face==Design::Swept||upright){
                double inner=upright?.631:blank?.747:.601;
                double outside=upright?.888:.953;
                double peak=fast?.507:upright?.341:.432;
                inset(1.,s*inner,s*outside,.164,.206,s*(inner+.077),s*(outside-.018),
                      peak-.011,peak+.051,.017,vent,blacktop,4,2);
                if(upright||face==Design::Swept){
                    moulding(1.,s*(inner+.069),s*(outside-.048),.242,.293,.027,tin,lens,3);
                }else{
                    inset(1.,s*(inner+.023),s*(outside-.023),.219,.258,s*(inner+.058),
                           s*(outside-.029),.256,.29,.03,satin,steel,3);
                }
            }
            if(!retro&&!bus){
                // Bonnet shut line between the pressed crease and the lamps.
                inset(1.,.01*s,.697*s,.985,.971,.01*s,.697*s,.996,.983,.006,tint(body,.58),paint,5);
            }
        }
        if(!split){
            // Flush central catch, without a manufacturer emblem.
            double h=line?.846:whole?.769:deep?.737:blank?.804:.779;
            double d=rough?.035:.042;
            moulding(1.,-d,d,h-.027,h+.027,.032,satin,steel,1);
        }
        if(upright||rough||fast)moulding(1.,-.774,.774,.089,.124,.031,rough?bump:rubber,blacktop,8);
    }
    platePanel(1.,z);
}
