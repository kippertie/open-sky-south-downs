// Camera-independent deck fit at the actual axles. Front and rear
// overhangs are different. A centre-of-body slope would put the front
// axle of a fire appliance or delivery van over the wrong piece of road.
template<class Deck>
inline Placement onDeck(const Chassis& spec,const Land& land,const Deck& deck,V p,V dir,
                     double range,double fade){
    double span=(spec.first().x-spec.last().x)*.5;
    double centre=.5*(spec.first().x+spec.last().x);
    double width=.5*(spec.first().centre()+spec.last().centre());
    auto fit=mount(land,deck,p,dir,span,width,range,fade,centre);
    // A heavy tyre squashes slightly on its contact patch.
    fit.p.z-=.019;
    return fit;
}
template<class Deck>
inline void tyreContact(const Chassis& spec,const RoadContact<Deck>& shade){
    if(!shade)return;
    const double mid=(spec.first().x+spec.last().x)*.5;
    const double half=(spec.first().x-spec.last().x)*.5;
    shade.spot(mid,0.,half+.785,spec.w,.186);
    for(auto a:spec)shade.tread(a.x,a.centre(),a.r,a.twin);
}
