// Occasional planted front sill. The trough follows the window reveal
// and stays below the opening. Colour variation comes from one dwelling
// and small differences between plants, not every triangle in the row.
if(!bay&&!door&&n==levels-1&&!h.endAccess()&&half>.536f&&
   axis+half+.144f<x&&axis-half-.144f>-x&&
   grain(key+6931u)<(h.row()?.217f:.169f)&&grain(key+i*562u+842u)<.762f&&
   bottom>baseAt(point(axis,0.f))+.61f){
    windowBox=true;
    float tray=bottom-.31f;
    float t=grain(key+4817u);
    Vec3 clay=t<.33f?Vec3{139,84,62}:t<.53f?Vec3{184,177,156}:
              t<.73f?Vec3{78,83,76}:Vec3{82,74,63};
    Vec3 leaf=grain(key+6311)<.64f?Vec3{65,84,46}:Vec3{77,98,62};
    prism(axis,front-.248f,half+.035f,.182f,tray,tray+.211f,clay,scaled(leaf,.73f),true);
    float flower=grain(key+6217);
    Vec3 bloom=flower<.37f?Vec3{167,56,51}:flower<.67f?Vec3{195,161,148}:
               flower<.81f?Vec3{135,101,138}:Vec3{199,187,131};
    for(int k=0;k<3;++k){
        float centre=axis+(k-1)*half*.641f;
        float height=tray+.34f+.113f*grain(key+551*i+2921*k);
        float v=front-.336f-.064f*grain(key+82*k);
        auto p=pt(centre-half*.392f,v+.127f,tray+.204f);
        auto q=pt(centre+half*.392f,v+.127f,tray+.204f);
        auto u=pt(centre,v-.049f,height),w=pt(centre-half*.242f,v+.201f,height+.011f);
        auto r=pt(centre+half*.242f,v+.213f,height-.012f);
        triangle(m,p,q,u,scaled(leaf,.83f));
        triangle(m,p,u,w,leaf);triangle(m,u,q,r,leaf);
        triangle(m,u,r,w,grain(key+k*45+i)<.31f?leaf:bloom);
    }
}
