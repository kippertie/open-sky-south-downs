from .outline import fused,match_points,shared
from .masses import *
from bake.maps import axes
x,y=388000,79800
g,m,_=fused(x,y)
sel=sh.intersects(g,sh.box(395910,81700,396270,82145))
g=g[sel];m=m[sel]
z=sh.area(g);pt,l,w,a=axes(g)
linked=shared(g,m,pt,z);ps=match_points(g,x,y)
for i,v in enumerate(pt):
    if l[i]<22:continue
    u=ps.get(i,[])
    x0,y0,ll,ww,aa=axis(v,(l[i],w[i],a[i]),linked.get(i),u,g[i])
    c,s=cos(aa),sin(aa)
    local=[((x-x0)*c+(y-y0)*s,(y-y0)*c-(x-x0)*s)for x,y in u]
    row=units(local,ll,ww,m[i,0])
    if row:continue
    print('%d %d L%.1f W%.1f fill%.2f kind=%d use=%d places %d'%(x0,y0,ll,ww,z[i]/ll/ww,m[i,0],kind(m[i,0],z[i],ll,ww,len(u),True),len(u)),sorted((round(float(a),1),round(float(b),1))for a,b in local)[:13])
