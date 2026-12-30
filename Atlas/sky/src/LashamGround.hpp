// Included within airdrome::Build. The surface outlines are reduced
// OpenStreetMap survey coordinates, in metres on the project's local grid.
// Original material and ageing details are supplied by the ground shader.
    struct LashamDeck { Paint colour; float material; double offset; };
    void lashamTriangle(V a,V b,V c,LashamDeck deck){
        double sides[]={ (b-a).length(),(c-b).length(),(a-c).length() };
        int longest=int(std::max_element(sides,sides+3)-sides);
        if(sides[longest]>8.){
            if(longest==1){auto p=a;a=b;b=c;c=p;}
            if(longest==2){auto p=c;c=b;b=a;a=p;}
            auto half=(a+b)*.5;
            lashamTriangle(a,half,c,deck);
            lashamTriangle(half,b,c,deck);
            return;
        }
        if((b-a).cross(c-a).z<0.)std::swap(b,c);
        for(auto p:{a,b,c}){
            auto q=groundAt(p.x,p.y,deck.offset);
            s.world.push_back({point(q),{0.f,0.f,deck.material},tone(deck.colour,1./255.),1.75f});
        }
    }
    void lashamDeck(std::initializer_list<V> outline,LashamDeck deck){
        auto start=s.world.size();
        std::vector<V> p(outline);
        auto twice=[](V a,V b,V c){return (b-a).cross(c-a).z;};
        double area=0.;
        for(size_t j=1;j+1<p.size();++j)area+=twice(p[0],p[j],p[j+1]);
        if(area<0.)std::reverse(p.begin(),p.end());
        while(p.size()>=3){
            bool found=false;
            for(size_t j=0;j<p.size();++j){
                size_t k=(j+1)%p.size(),h=(j+p.size()-1)%p.size();
                auto a=p[h],b=p[j],c=p[k];
                double t=twice(a,b,c);
                if(t<-.0001)continue;
                if(t>.0001){
                    bool inside=false;
                    for(size_t v=0;v<p.size();++v){
                        if(v==j||v==k||v==h)continue;
                        auto u=p[v];
                        if(twice(a,b,u)>=0.&&twice(b,c,u)>=0.&&twice(c,a,u)>=0.){
                            inside=true;
                            break;
                        }
                    }
                    if(inside)continue;
                    lashamTriangle(a,b,c,deck);
                }
                p.erase(p.begin()+j);
                found=true;
                break;
            }
            if(!found)break;
        }
        finish(start,2150.f,false);
    }
    void lashamRoad(std::initializer_list<V> centre,double width,LashamDeck deck){
        if(centre.size()<2)return;
        auto start=s.world.size();
        auto xy=centre.begin();
        auto normal=[](V a,V b){
            auto dir=(b-a).unit();
            return V{dir.y,-dir.x,0.};
        };
        V previous=normal(xy[0],xy[1]);
        V a=xy[0]-previous*(width*.5),b=xy[0]+previous*(width*.5);
        for(size_t j=1;j<centre.size();++j){
            auto u=normal(xy[j-1],xy[j]);
            auto v=j+1<centre.size()?normal(xy[j],xy[j+1]):u;
            auto bisect=(u+v).unit();
            auto edge=bisect*(width*.5/std::max(.61,bisect.dot(u)));
            auto c=xy[j]+edge,d=xy[j]-edge;
            lashamTriangle(a,b,c,deck);
            lashamTriangle(a,c,d,deck);
            a=d;b=c;
        }
        finish(start,2150.f,false);
    }
    void lashamParkingRow(V head,double bearing,int count,int seed,double fill=1.){
        V facing=heading(bearing),side=heading(bearing+pi*.5);
        auto paint=LashamDeck{{180,178,159},46.f,.104};
        for(int j=0;j<=count;++j){
            auto p=head+side*((j-.5)*2.6);
            auto a=p-facing*2.26,b=p+facing*2.26;
            auto l=side*.044;
            lashamDeck({a-l,a+l,b+l,b-l},paint);
            if(j==count||ridge::grain(seed+j*515)>fill)continue;
            auto at=head+side*(j*2.6+.26*(ridge::grain(seed+j*25)-.5));
            car(at.x,at.y,bearing+.11*(ridge::grain(seed+j*361)-.5)+(j%3==2?pi:0.),seed+j,1,.087);
        }
    }
    void lashamGround(){
        constexpr LashamDeck Asphalt{{103,103,98},44.f,.051},Access{{110,109,103},44.f,.067},
                             Concrete{{145,142,130},45.f,.079},Apron{{138,136,127},45.f,.061};
        // The gliding perimeter, the two entrance arms and the branch at
        // the western approach are discontinuous surfaces of different age.
        lashamRoad({{-35034.9,35592.9},{-34992.4,35613.3},{-34705.3,35701.8},{-34631.2,35727.8},
                    {-34491.0,35739.2},{-34314.7,35754.1},{-34275.9,35755.9},{-34040.0,35772.2},
                    {-33850.1,35789.0},{-33795.3,35790.6},{-33414.0,35738.4},{-33389.8,35723.0},
                    {-33374.6,35704.5},{-33370.9,35690.0}},7.4,Asphalt);
        lashamRoad({{-34473.2,35795.2},{-34490.4,35791.1},{-34503.0,35782.7},{-34507.4,35772.2},
                    {-34507.9,35737.2}},11.,Access);
        lashamRoad({{-34400.5,35807.7},{-34376.7,35809.8},{-34354.1,35802.6},{-34335.2,35792.4},
                    {-34321.6,35782.1},{-34315.8,35767.6},{-34314.7,35754.1}},12.2,Access);
        lashamRoad({{-34475.,35795.2},{-34443.,35801.8},{-34400.5,35807.7}},7.9,Access);
        lashamRoad({{-34302.2,35755.4},{-34309.8,35803.},{-34303.1,35848.},
                    {-34298.6,35878.},{-34284.4,35924.},{-34279.,35942.}},6.7,Asphalt);
        lashamRoad({{-34299.,35865.},{-34264.,35848.},{-34237.,35859.},{-34210.,35865.},
                    {-34164.,35854.},{-34130.,35832.},{-34096.,35812.},{-34056.,35802.}},5.6,Asphalt);
        // The west-side service walk joins the cars and gliding perimeter.
        lashamRoad({{-34297.5,35755.0},{-34288.4,35774.8},{-34273.1,35783.4},
                    {-34266.1,35788.1},{-34263.8,35807.2},{-34265.6,35832.8}},3.2,Access);
        // Repaired pavement on either flank of the tug and briefing hangars.
        lashamDeck({{-34517.,35740.},{-34516.,35771.},{-34504.,35793.},{-34480.,35802.},
                    {-34462.,35794.},{-34454.,35776.},{-34463.,35756.},{-34491.,35748.}},Apron);
        lashamDeck({{-34468.,35756.},{-34436.,35750.},{-34392.,35752.},{-34387.,35761.},
                    {-34398.,35777.},{-34408.,35786.},{-34444.,35780.}},Concrete);
        // Existing concrete parking courts. Their grass islands are kept
        // open at the irregular east edges.
        lashamDeck({{-34358.3,35866.7},{-34355.7,35878.9},{-34351.3,35882.4},{-34337.1,35883.9},
                    {-34329.8,35882.1},{-34320.6,35868.2},{-34312.6,35865.8},{-34304.8,35869.1},
                    {-34302.6,35874.5},{-34297.3,35845.2},{-34324.3,35850.5},{-34337.0,35847.5},
                    {-34352.7,35849.6}},Concrete);
        lashamDeck({{-34278.5,35851.3},{-34270.0,35848.6},{-34258.6,35853.6},{-34256.8,35861.9},
                    {-34252.0,35867.3},{-34238.0,35870.9},{-34226.1,35866.5},{-34217.3,35853.8},
                    {-34228.8,35837.7},{-34235.9,35835.4},{-34247.4,35839.5},{-34278.2,35829.1},
                    {-34282.4,35855.6}},Concrete);
        lashamParkingRow({-34350.,35863.},.09,9,26,.73);
        lashamParkingRow({-34340.,35873.},2.9,7,84,.65);
        lashamParkingRow({-34272.4,35840.4},-.17,9,139,.73);
        lashamParkingRow({-34247.5,35863.},.19,7,195,.79);

        // Retain the graded apron outline from the RWY surface survey.
        // Renew the two surveyed access routes using a softer joint colour
        // near the concrete, where traffic has worn the older asphalt.
        lashamRoad({{-35183.1,35277.6},{-35125.5,35232.0},{-35078.8,35216.1},{-35036.3,35209.4},
                    {-34995.3,35211.6},{-34952.1,35221.5},{-34887.3,35252.4}},12.6,Asphalt);
        constexpr LashamDeck Service{{128,127,118},44.f,.121};
        lashamRoad({{-34887.3,35252.4},{-34856.8,35264.},{-34828.1,35278.7},{-34798.4,35293.6},
                    {-34770.4,35301.4},{-34728.2,35313.8},{-34674.9,35329.6},{-34635.6,35339.3}},
                   8.3,Service);
        lashamRoad({{-34771.3,35013.5},{-34734.9,35021.2},{-34713.3,35032.7},{-34703.8,35047.8},
                    {-34709.4,35076.4},{-34737.,35108.},{-34798.1,35148.7}},6.7,Asphalt);
        lashamRoad({{-34798.1,35148.7},{-34728.3,35171.5}},8.6,Service);
        lashamDeck({{-34721.4,35141.2},{-34715.2,35124.2},{-34639.6,35151.6},{-34641.9,35159.0},
                    {-34634.6,35170.4},{-34623.5,35177.5},{-34610.4,35177.0},{-34600.4,35165.4},
                    {-34602.2,35147.3},{-34651.8,35107.1},{-34645.4,35090.4},{-34659.6,35085.9},
                    {-34664.9,35100.4},{-34699.0,35075.1},{-34692.8,35056.9},{-34708.0,35053.1},
                    {-34714.0,35074.9},{-34720.4,35075.6},{-34741.3,35135.0}},Concrete);
        lashamDeck({{-34838.7,35147.0},{-34824.8,35144.0},{-34833.2,35069.4},{-34873.3,35080.2}},Concrete);
        lashamParkingRow({-34868.1,35082.8},.215,12,16,.69);
        lashamParkingRow({-34840.5,35100.1},-1.42,13,101,.79);
        lashamParkingRow({-34736.,35131.},-.34,7,41,.77);
        lashamParkingRow({-34713.1,35121.8},-2.79,10,152,.74);
        lashamParkingRow({-34650.3,35118.2},-.63,12,274,.72);

        // A few modest aircraft stand marks beside the rebuilt apron.
        for(auto a:{V{-34848.,35328.},V{-34820.,35360.},V{-34671.,35347.},V{-34622.,35295.},
                    V{-34851.,35246.},V{-34783.,35152.}}){
            V n=heading(.350),r=heading(.350+pi*.5);
            constexpr LashamDeck mark{{189,156,76},46.f,.15};
            lashamDeck({a-r*.072,a+r*.072,a+r*.072+n*11.,a-r*.072+n*11.},mark);
            lashamDeck({a-r*1.4-n*.071,a+r*1.4-n*.071,a+r*1.4+n*.071,a-r*1.4+n*.071},mark);
        }
    }
