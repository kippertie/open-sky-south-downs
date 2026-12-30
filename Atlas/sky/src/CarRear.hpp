void rearTrim(){
    auto style=a.cut.face;
    const bool barn=bus&&!a.has(Forward);
    const bool square=style==Design::Square,low=cabrio||style==Design::Slit;
    const bool loop=a.has(Round|Bubble),classic=a.has(Old|Forward);
    const bool cargo=bus||flatbed||expedition();
    const bool longLight=style==Design::Stream||style==Design::Visor||style==Design::Slit;
    const bool gate=!a.has(Boot|Tub|Commercial)&&!cabrio;
    const double w0=cargo?.771:gate?.688:.621;
    const P joint=tint(pane,.476);
    const P wine{123,26,25},smoke{72,29,27};
    double plateZ=gate?.567:.492;
    if(a.has(Spare))plateZ=.296;
    else if(barn)plateZ=.518;
    else if(low)plateZ=.421;
    if(cargo||loop||square){
        for(double s:{-1.,1.}){
            // Separate rear lights on the wings, independent of the doors.
            double x=loop?.791:barn?.892:.803;
            double radius=loop?.128:barn?.079:.098;
            double bottom=flatbed?.45:expedition()?.351:barn?.472:.518;
            double top=barn?.971:expedition()?.686:loop?.897:.928;
            auto strip=[&](double y,double h,double width,double depth,P c,float m=lens){
                double l=radius*width;
                double z0=mix(bottom,top,y),z1=mix(bottom,top,h);
                inset(-1.,s*(x-l),s*(x+l),z0,z0+.006,s*(x-l*.93),s*(x+l*.96),z1,z1+.007,
                      depth,c,m,4,1);
            };
            strip(.0,1.,1.,.013,loop?smoke:wine);
            if(fine()){
                strip(.058,.912,.859,.023,cherry);
                strip(.137,.341,.763,.031,P{190,190,173});
                if(classic||cargo)strip(.585,.859,.791,.032,P{215,122,53});
                else{
                    strip(.407,.771,.552,.031,smoke);
                    strip(.546,.607,.622,.038,red);
                }
            }
        }
    }else{
        if(longLight)moulding(-1.,-.597,.597,.757,.843,.017,wine,lens,9);
        if(low)optics(-1.,.393,.671,.872,.658,.906,1.209,.013,.051);
        else if(style==Design::Split)optics(-1.,.402,.741,.901,.626,.93,1.207,.057,.047);
        else if(style==Design::Vee)optics(-1.,.447,.782,.877,.683,.917,1.256,.077,.057);
        else if(style==Design::Swept||style==Design::Pebble)
            optics(-1.,.531,.642,.774,.612,.949,1.152,.081,.086);
        else if(style==Design::Shield)
            optics(-1.,.341,.725,.848,.614,.979,1.149,.022,.018);
        else optics(-1.,.409,.717,.885,.655,.943,1.146,.058,.039);
    }
    if(fine()){
        // The tailgate shuts behind the bumper, clear of the reflectors.
        double rim=cargo?.336:.37;
        if(loop)rim=.326;
        if(barn||flatbed||gate||a.has(Boot)){
            moulding(-1.,-w0,w0,rim,rim+.013,.011,joint,blacktop,9);
            for(double s:{1.,-1.}){
                inset(-1.,s*(w0-.014),s*w0,rim,rim,s*(w0+.011),s*(w0+.021),
                    .999,.999,.013,joint,blacktop,1,3);
            }
            if(!a.has(Spare)){
                moulding(-1.,-.337,.337,plateZ+.122,plateZ+.14,.019,pane,paint,5);
                moulding(-1.,-.123,.123,plateZ+.111,plateZ+.137,.025,rubber,blacktop,2);
            }
        }
        if(barn||flatbed){
            moulding(-1.,.024,.187,.689,.746,.029,vent,blacktop,2);
            if(barn)moulding(-1.,-.009,.009,.37,1.,.019,slate,blacktop,1);
        }else if(!a.has(Spare)){
            moulding(-1.,-.054,.054,.793,.841,.023,rail,steel,1);
        }
        if(rough||swift||bus)moulding(-1.,-.819,.819,.085,.217,.012,rubber,blacktop,9);
        if(rough||bus)moulding(-1.,-.53,.53,.087,.148,.023,rough&&!classic?rail:bump,steel,7);
        for(double s:{1.,-1.}){
            if(!classic)moulding(-1.,s*.728,s*.927,.251,.286,.019,cherry,lens,4);
            if(!a.has(Electric)&&(swift||s>0.)&&!bus){
                double x=back+.008,z=chine+.027,y=.562*w*s;
                rod({x+.16,y,z},{x+.002,y,z},.042,rail,steel,7,true);
                rod({x+.001,y,z},{x-.002,y,z},.034,soot,blacktop,7,true);
            }
        }
    }
    platePanel(-1.,plateZ);
}
