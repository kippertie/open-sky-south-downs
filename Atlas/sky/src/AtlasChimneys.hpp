// Inside the close-pass stack. A capped or replaced group of flues is
// chosen once for the shared chimney. Keep the breast under a shallow
// crown rather than planting two equal black prisms on every roof.
{
    float stone=grain(key+5610u);
    Vec3 cap=stone<.38f?Vec3{153,132,110}:stone<.65f?Vec3{149,137,123}:Vec3{129,111,93};
    prism(i,throat,.478f,.356f,top-.108f,top+.05f,cap,scaled(cap,.83f),true);
    bool sealed=grain(key+7521u)<.106f;
    int count=sealed?0:communal&&grain(key+2160)<.37f?4:grain(key+1237)<.19f?1:2;
    float size=.33f+.277f*grain(key+4466u);
    float age=grain(key+5834);
    Vec3 brick=age<.32f?Vec3{159,91,61}:age<.52f?Vec3{149,131,107}:age<.83f?Vec3{122,83,62}:Vec3{81,73,65};
    constexpr float du[7]={1.f,.5f,-.5f,-1.f,-.5f,.5f,1.f};
    constexpr float dv[7]={0.f,.8660254f,.8660254f,0.f,-.8660254f,-.8660254f,0.f};
    for(int flue=0;flue<count;++flue){
        float at=i+(count==1?0.f:flue%2?.199f:-.199f);
        float back=throat+(count<4?0.f:flue<2?-.16f:.16f);
        float peak=top+size+.082f*grain(key+7124u+flue);
        float radius=(count<4?.140f:.124f)*(.93f+.087f*grain(key+270));
        Vec3 flesh=scaled(brick,.90f+.18f*grain(key+2002+flue));
        auto ring=[&](int j,float height,float scale){
            return pt(at+radius*du[j]*scale,back+radius*dv[j]*scale,height);
        };
        Vec3 opening=scaled(flesh,.26f);
        Vec3 centre=pt(at,back,peak-.024f);
        for(int k=0;k<6;++k){
            auto a=ring(k,top+.046f,1.03f),b=ring(k+1,top+.046f,1.03f);
            auto c=ring(k+1,peak,.84f),d=ring(k,peak,.84f);
            quad(m,a,b,c,d,flesh,.76f);
            triangle(m,d,c,centre,opening);
        }
    }
}
