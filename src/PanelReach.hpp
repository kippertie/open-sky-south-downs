// Inside cockpit::pilot. Position the existing Manus keys around a
// specific point in the local panel plane. Finger lengths and the seam
// through the forearm are unchanged. All poses are in metres.
inline Hand electricHand(const Hand& rest,const Linkage& c,PilotMotion p){
    using M=PilotMotion;
    // Give flight controls priority. A hard left/forward deflection puts
    // the column in the reach corridor. Keep the wrist above the knee
    // instead of driving it through the hand on the LX grip. The operator's
    // electrical commands still work at full control displacement.
    bool lower=p.task==M::Guard||p.task==M::Contactor;
    double left=std::max(0.,-c.stick);
    double busy=lower?blend((left+.47*std::max(0.,-c.pull)-.118)/.193):
                  p.task==M::Encoder?blend((left-.138)/.154):0.;
    if(busy>0.){
        p.reach=std::min(p.reach,float(1.-.56*busy));
        p.turn*=float(1.-busy);
    }
    const double close=p.turn;
    bool grip=p.task==M::Encoder&&!p.pressing;
    P target,anchor,axis;
    double roll;
    if(grip){
        // The 12.4 mm dial is narrower than the DV panel. Continue the
        // thumb/index opposition along the last stroke. The midpoint of
        // the two distal pads stays on the shaft while the wrist turns.
        axis=P{.72,1.,-.53}.unit();roll=-.305-p.spin;
        anchor={.037237,.095279,-.05991};
        target=jm(-90.3,-27.,-4.)+jmN*(.00944+.027*(1.-close));
    }else{
        // Index finger extended. Reach from outside the red guard and
        // leave the upper part of the hand out of the instrument glass.
        axis=P{.065,1.,-.25}.unit();roll=1.17;
        anchor={.02795,.13143,-.05715};
        if(p.task==M::Guard||p.task==M::Contactor){
            // Curl the last three fingers towards the palm and reach the
            // lower switches from the left, clear of a forward stick.
            axis=P{-.19,1.,-.16}.unit();roll=p.task==M::Contactor?-.29:-.66;
            anchor={.0249,.1316,-.0554};
        }
        if(p.task==M::Guard){
            auto q=jm(-37.9,-101,-5);
            auto transform=pose(Part{"",fcuCover,q,{}},c);
            // Lead with the bottom edge until its corner rolls upwards.
            P edge=jm(-37.9,-139.82,-14.25);
            target=transform.pointAt(edge)+jmN*.00082;
        }else if(p.task==M::Encoder){
            target=jm(-90.3,-27.,-4.)+jmN*(.01139-.00118*p.push);
        }else{
            bool instrument=p.task==M::Instrument;
            P q=instrument?jm(-81.,17.,-6.3):jm(-37.9,-121,-5.7);
            auto transform=pose(Part{"",instrument?fcuSwitch:fcuMain,q,{}},c);
            P tip=transform.vector(jmN*(instrument?.009:.006)-jmUp*(instrument?.0035:.0034));
            double lean=std::abs(jmUp.dot(tip.unit()));
            target=q+tip+jmN*(.00036+(instrument?.00145:.00210)*lean);
        }
        target=target+jmN*(.024*(1.-close));
    }
    P right=axis.cross(Y).unit(),up=right.cross(axis);
    P across=right*cos(roll)-up*sin(roll),vertical=up*cos(roll)+right*sin(roll);
    auto orient=[&](P v){return X*across.dot(v)+jmUp*vertical.dot(v)-jmN*axis.dot(v);};
    Hand pose{target,orient(Z),orient(Y),orient(X)};
    pose.origin=target-(pose.wrist()-pose.origin)-orient(anchor);
    double low=p.task==M::Guard||p.task==M::Contactor?1.:0.;
    Hand h=between(rest,pose,p.reach,{-.018,-.042,.115+.034*low},-1);
    // Sweep the fingertips in from the side, clear of the stick head.
    h.origin=h.origin+(Z*.051-X*.009)*(low*blend((p.reach-.57)/.26)*(1.-blend((p.reach-.82)/.18)));
    h.panelReach=blend((p.reach-.02)/.21);
    h.pinch=blend((p.reach-.035)/.68);
    h.touch=grip?.91+.514*close:0.;
    return h;
}
