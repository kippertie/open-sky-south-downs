// Skinned along a succession of cross-sections. A single ring at the
// elbow and knee connects the two portions of a limb even in deep flexion.
// A minimally rotating frame keeps cloth seams on the same side of a bend.
struct LimbRing {P p;float width,depth;P colour;};
void trailLimb(std::initializer_list<LimbRing> steps,int n){
    struct Tip{P p,n;};
    Tip last[10],next[10];
    P x{1,0,0},axis{};
    float ca[10],sa[10];
    for(int i=0;i<n;++i){ca[i]=float(cos(i*tau/n));sa[i]=float(sin(i*tau/n));}
    for(auto q=steps.begin();q!=steps.end();++q){
        const bool first=q==steps.begin(),final=q+1==steps.end();
        const P prior=first?P{}:norm(q->p-(q-1)->p);
        const P following=final?P{}:norm((q+1)->p-q->p);
        axis=norm(prior+following);
        P y=cross(axis,x);
        if(y.x*y.x+y.y*y.y+y.z*y.z<.012f)y=cross(axis,P{0,1,0});
        y=norm(y);x=cross(y,axis);
        const auto& a=first?*q:*(q-1);
        const auto& b=final?*q:*(q+1);
        auto d=b.p-a.p;
        const float slope=std::clamp(.5f*(a.width+a.depth-b.width-b.depth)/
            std::sqrt(.0003f+d.x*d.x+d.y*d.y+d.z*d.z),-.75f,.75f);
        for(int i=0;i<n;i++){
            next[i]={q->p+x*(q->width*ca[i])+y*(q->depth*sa[i]),
                     norm(x*ca[i]+y*sa[i]+axis*slope)};
        }
        if(!first){
            auto put=[&](Tip t){v(t.p,t.n,q->colour);};
            for(int i=0,j=n-1;i<n;j=i++){
                put(last[j]);put(last[i]);put(next[i]);
                put(last[j]);put(next[i]);put(next[j]);
            }
        }
        for(int i=0;i<n;i++)last[i]=next[i];
    }
}
void trailArm(P shoulder,P elbow,P hand,float side,trailfit::Figure fit,
              const trailfit::Outfit& kit,P skin,int level){
    const float c=fit.cap,f=fit.arm;
    const auto coat=kit.jacket,edge=kit.trim*.82f;
    const auto a=elbow-shoulder,b=hand-elbow;
    if(!level){
        const auto sleeve=shoulder+a*.482f;
        const auto yoke=shoulder+P{-side*.047f,0.f,.051f};
        rod(yoke,shoulder+a*.074f,c*.64f,c,coat,4);
        if(kit.shortSleeve){
            rod(shoulder,sleeve,c,.050f*f,coat,4);
            rod(sleeve,elbow,.047f*f,.037f*f,skin,4);
        }else rod(shoulder,elbow,c,.049f*f,coat,4);
        rod(elbow,hand,kit.shortSleeve?.042f*f:.05f*f,kit.shortSleeve?.029f:.04f,kit.shortSleeve?skin:coat,4);
        return;
    }
    // The sleeve grows out of the sloping yoke, avoiding a spherical
    // shoulder pad. Short sleeves end in a turned hem over the biceps.
    const auto top=shoulder+P{-side*c*.969f,-.006f,c*.877f};
    const auto crown=shoulder+P{-side*c*.20f,0,c*.57f};
    if(kit.shortSleeve){
        const float stop=kit.role==trailfit::Runner?.371f:.496f;
        if(level>1){
            trailLimb({
                {top,c*.44f,c*.56f,coat},{crown,c*.834f,c*.989f,coat},
                {shoulder+a*.047f,c,c*1.10f,coat},
                {shoulder+a*.232f,c*.976f,c*1.036f,coat},
                {shoulder+a*(stop-.04f),.052f*f,.056f*f,coat},
                {shoulder+a*stop,.052f*f,.055f*f,coat*.819f},
                {shoulder+a*(stop+.015f),.045f*f,.049f*f,coat*.73f},
                {shoulder+a*.71f,.046f*f,.051f*f,skin},
                {elbow,.037f*f,.039f*f,skin*.952f},
                {elbow+b*.227f,.0415f*f,.045f*f,skin},
                {elbow+b*.448f,.038f*f,.043f*f,skin},
                {elbow+b*.798f,.029f*f,.031f*f,skin},
                {hand,.026f*f,.024f*f,skin}
            },8);
        }else trailLimb({{top,c*.66f,c*.71f,coat},{shoulder,c,c,coat},
                {shoulder+a*stop,.05f*f,.055f*f,coat},{elbow,.037f*f,.042f*f,skin},
                {elbow+b*.307f,.042f*f,.043f*f,skin},{hand,.026f,.026f,skin}},5);
    }else{
        if(level>1)trailLimb({
            {top,c*.51f,c*.58f,coat},{crown,c*.80f,c*1.01f,coat},
            {shoulder+a*.035f,c,c*1.15f,coat},{shoulder+a*.247f,c*.952f,c*1.087f,coat},
            {shoulder+a*.604f,.056f*f,.062f*f,coat},
            {shoulder+a*.865f,.054f*f,.055f*f,coat*.972f},
            {elbow,.049f*f,.051f*f,coat*.933f},
            {elbow+b*.128f,.052f*f,.051f*f,coat},
            {elbow+b*.487f,.049f*f,.051f*f,coat},
            {elbow+b*.799f,.042f*f,.045f*f,coat},
            {elbow+b*.88f,.046f*f,.043f*f,coat*.941f},
            {elbow+b*.904f,.04f*f,.04f*f,edge},
            {hand,.036f*f,.035f*f,edge}},8);
        else trailLimb({{top,c*.69f,c*.69f,coat},{shoulder,c,c*1.1f,coat},
                {shoulder+a*.59f,.058f*f,.064f*f,coat},
                {elbow,.049f*f,.051f*f,coat},{elbow+b*.41f,.051f*f,.05f*f,coat},
                {hand,.037f,.037f,coat}},5);
    }
}
void trailLeg(P upper,P knee,P ankle,float side,trailfit::Figure fit,
              const trailfit::Outfit& kit,P skin,int level){
    const auto p=kit.trousers,sock=kit.trim*1.13f;
    const auto thigh=knee-upper,shin=ankle-knee;
    const float w=fit.leg;
    if(!level){
        if(kit.shorts){
            const auto cuff=upper+thigh*.654f;
            rod(upper,cuff,.091f*w,.069f*w,p,4);
            rod(cuff,knee,.062f*w,.049f*w,skin,4);
        }else rod(upper,knee,.092f*w,.064f*w,p,4);
        rod(knee,ankle,(kit.shorts?.056f:.067f)*w,(kit.shorts?.038f:.048f)*w,kit.shorts?skin:p,4);
        return;
    }
    const int n=level==2?8:5;
    // The thigh carries its mass above the knee. The greatest rearward
    // projection of the calf is a third of the way down the shin.
    if(level==1){
        const float stop=kit.role==trailfit::Runner?.418f:.632f;
        const auto bare=kit.shorts?skin:p;
        trailLimb({{upper,.086f*w,.105f*w,p},{upper+thigh*.292f,.086f*w,.098f*w,p},
            {upper+thigh*stop,.076f*w,.082f*w,p},{knee,.056f*w,.058f*w,bare},
            {knee+shin*.37f+P{0,-.009f,0},.061f*w,.065f*w,bare},
            {knee+shin*.771f,.041f*w,.05f*w,bare},{ankle,.043f*w,.048f*w,kit.shorts?sock:p}},n);
    }else if(kit.shorts){
        const float stop=kit.role==trailfit::Runner?.409f:.643f;
        const float sockTop=kit.role==trailfit::Runner?.856f:.711f;
        const auto end=upper+thigh*stop;
        trailLimb({
            {upper,.079f*w,.104f*w,p},
            {upper+thigh*.251f,.087f*w,.099f*w,p},
            {end-thigh*.038f,.078f*w,.084f*w,p},
            {end,.079f*w,.085f*w,p*.854f},
            {end+thigh*.012f,.066f*w,.074f*w,p*.684f},
            {upper+thigh*.776f,.058f*w,.066f*w,skin},
            {knee-thigh*.079f,.052f*w,.055f*w,skin},
            {knee,.049f*w,.052f*w,skin},
            {knee+shin*.103f,.046f*w,.047f*w,skin*.977f},
            {knee+shin*.353f+P{.004f*side,-.012f,0},.055f*w,.062f*w,skin},
            {knee+shin*.544f+P{0,-.009f,0},.048f*w,.052f*w,skin},
            {knee+shin*sockTop,.039f*w,.041f*w,skin},
            {knee+shin*(sockTop+.044f),.042f*w,.045f*w,sock*.78f},
            {ankle,.036f*w,.041f*w,sock}},n);
    }else{
        trailLimb({{upper,.082f*w,.108f*w,p},
            {upper+thigh*.315f,.088f*w,.102f*w,p},
            {upper+thigh*.684f,.074f*w,.086f*w,p},
            {knee-thigh*.104f,.069f*w,.067f*w,p*.952f},
            {knee,.065f*w,.066f*w,p*.991f},
            {knee+shin*.116f,.068f*w,.067f*w,p*.918f},
            {knee+shin*.369f+P{0,-.007f,0},.066f*w,.071f*w,p},
            {knee+shin*.806f,.053f*w,.06f*w,p},
            {knee+shin*.897f,.058f*w,.061f*w,p*.873f},
            {ankle+P{0,0,.003f},.053f*w,.059f*w,p}},n);
    }
}

