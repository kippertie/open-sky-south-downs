// The footprint fitter can leave a strip, only a few metres deep,
// along a projecting part of a taller building. A rule for tiny sheds
// must not create a four-storey blank wall there. The larger wall masks
// the inward windows. Never infer a door, steps or balcony from a sliver.
if(h.fit&&h.use==3&&!(h.fit&4)&&!h.survey.trade()&&
   (h.fabric==8||h.fabric==16||h.fabric==17)&&h.w<4.1f&&h.w>=1.65f&&
   h.l>=5.85f&&height>=5.4f){
    const bool home=h.fabric==8;
    int floors=storeys(h);
    float course=std::min(height/std::max(1,floors),4.14f);
    const int lights=std::clamp(int(h.l*(home?.278f:.255f)+.27f),1,22);
    float slot=h.l/lights;
    bool stair=lights==1||(!home&&lights>3&&grain(key+1590u)<.46f);
    Vec3 sill=finish==Brick?Vec3{179,156,135}:Vec3{166,167,158};
    int frame=grain(key+643u)<.31f?7:6;
    for(int j=0;j<2;++j){
        float d=j?1.f:-1.f;
        auto band=[&](float a,float b,float extension,float low,float high,Vec3 colour){
            auto pos=[&](float u,float v){return pt(-u*d,d*(y+extension),v);};
            quad(m,pos(a,low),pos(b,low),pos(b,high),pos(a,high),colour);
        };
        for(int i=0;i<lights;++i){
            float u=slot*(i+.5f)-x;
            bool landing=stair&&i==lights/2;
            float w=std::min(slot*.323f,landing?.556f:home?.644f+grain(key+1709u+i/2)*.211f:.94f);
            if(landing)band(u-w-.22f,u+w+.22f,.088f,lowest-.194f,eave-.16f,scaled(wall,.722f));
            float base=baseAt(pt(-d*u,d*y,z));
            for(int n=0;n<floors;++n){
                float top=eave-.53f-course*n;
                float bottom=std::max(base+.573f,top-std::min(landing?1.818f:home?1.341f:1.66f,course*.577f));
                if(top-bottom<.651f)continue;
                uint32_t seed=key+n*8143u+i*4469u+j*533u;
                band(u-w,u+w,.155f,bottom,top,scaled({123,134,141},.72f+.41f*grain(seed)));
                int kind=home&&!landing&&grain(key+949u)<.52f?Sash:Casement;
                int tag=home?glassTag(h,kind,i/3+n*12,(j*32+i)*8+n):
                            2048|kind|(frame<<4)|(int(3.99f*grain(seed+419u))<<7)|(int(3.99f*grain(seed+345u))<<9);
                opening(m,tag);
                if(landing||grain(key+183u)>.251f)
                    band(u-w-.096f,u+w+.096f,.212f,bottom-.117f,bottom-.016f,sill);
            }
        }
    }
    return;
}
