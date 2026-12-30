// Standalone, CPU-only survey of procedural people. See the development measurements in the trail documentation.
#include "Life.cpp"
#include "PlacesExhibit.hpp"
#include "RoadRiders.hpp"
#include "WaterExhibit.hpp"
#include "CockpitAsset.hpp"
#include <iomanip>
#include <iostream>
#include <limits>

namespace survey {
using V = Axis;

struct Extent {
    double lo = std::numeric_limits<double>::infinity();
    double hi = -std::numeric_limits<double>::infinity();
    void add(double n) { lo = std::min(lo, n); hi = std::max(hi, n); }
    double width() const { return hi >= lo ? hi - lo : std::numeric_limits<double>::quiet_NaN(); }
};

double projection(const Vertex& p, V axis) { return airside::xyz(p.p).dot(axis); }

Extent bounds(const Mesh& mesh, V axis) {
    Extent range;
    for (const auto& vertex : mesh) range.add(projection(vertex, axis));
    return range;
}

// The projection of triangle edges clipped to the horizontal band gives its exact silhouette span.
Extent slice(const Mesh& mesh, V across, double bottom, double top) {
    Extent range;
    for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
        for (size_t j = 0; j < 3; j++) {
            const auto& a = mesh[i + j];
            const auto& b = mesh[i + (j + 1) % 3];
            const double x = projection(a, across), y = projection(b, across);
            if (a.p.z >= bottom && a.p.z <= top) range.add(x);
            if (a.p.z == b.p.z) continue;
            for (const auto level : {bottom, top}) {
                const double t = (level - a.p.z) / (b.p.z - a.p.z);
                if (t >= 0. && t <= 1.) range.add(x + t * (y - x));
            }
        }
    }
    return range;
}

void row(std::string_view subject, std::string_view variant, int detail, uint32_t seed,
         double phase, std::string_view method, std::string_view metric, double value,
         double bottom = std::numeric_limits<double>::quiet_NaN(),
         double top = std::numeric_limits<double>::quiet_NaN()) {
    std::cout << subject << ',' << variant << ',' << detail << ',' << seed << ',' << phase << ',' << method
              << ',' << metric << ',' << value << ',' << bottom << ',' << top << '\n';
}

void figureMetrics(std::string_view subject, std::string_view variant, int detail, uint32_t seed,
                   double phase, const Mesh& mesh, V across, double shoulder, double hip, double measureScale = 1.) {
    const auto height = bounds(mesh, {0, 0, 1});
    row(subject, variant, detail, seed, phase, "triangle bounds", "pose height", height.width());
    row(subject, variant, detail, seed, phase, "triangle bounds", "pose top", height.hi);
    const auto band = [&](std::string_view label, double low, double high) {
        row(subject, variant, detail, seed, phase, "triangle projected band", label,
            slice(mesh, across, low, high).width(), low, high);
    };
    band("upper shoulder breadth", shoulder - .045 * measureScale, shoulder + .05 * measureScale);
    band("hip-region breadth", hip - .045 * measureScale, hip + .045 * measureScale);
}

void places() {
    using namespace activity::places;
    for (const uint32_t seed : {4736u, 5474u, 7355u, 5966u, 6089u, 6458u}) {
        for (int detail = 0; detail <= 2; detail++) {
            Kit basic = homeKits[seed % std::size(homeKits)];
            Kit worker{{177,141,59},{210,212,189},{77,85,81},{65,67,62},
                    true,true,false,false,CasualLayer,FixedSize,.91f,.99f};
            const Kit kits[] = {basic, spectatorKit(seed, true), fellKit(seed), volunteerKit(seed), backholdKit(seed), worker};
            constexpr const char* labels[] = {"club-kit", "raincoat", "running-vest", "volunteer", "wrestler", "machinery-driver"};
            for (int i = 0; i < int(std::size(kits)); i++) {
                Mesh mesh;
                Shape shape{mesh, Frame{{}}};
                const double phase = .44, t = phase * 5.46;
                const auto action = i == 5 ? CabDrive : activity::places::Stand;
                const Gesture gesture{action, phase};
                personFigure(shape, kits[i], gesture, t, seed, detail, [](V) { return 0.; });
                const double scale = figureScale(kits[i], seed);
                const auto fit = fitFor(kits[i],seed);
                const auto anchors = fittedPose(gesture,t,seed,fit);
                const double shoulder = .5*(anchors.shoulder[0].z+anchors.shoulder[1].z);
                figureMetrics("places", labels[i], detail, seed, phase, mesh, {1, 0, 0}, shoulder, anchors.hip.z, scale);
                mesh.clear();
                torso(shape,anchors,fit,kits[i],detail,seed);
                row("places", labels[i], detail, seed, phase, "torso geometry only", "torso maximum breadth", bounds(mesh, {1, 0, 0}).width());
                if (!skirt(kits[i].cut)) {
                    mesh.clear();
                    seatCloth(shape,anchors.hip,fit,kits[i],detail);
                    row("places", labels[i], detail, seed, phase, "isolated pelvis clothing", "pelvis maximum breadth", bounds(mesh, {1, 0, 0}).width());
                }
                mesh.clear();
                head(shape, anchors.face, scale, seed, kits[i], detail);
                row("places", labels[i], detail, seed, phase, "head assembly bounds", "head width including accessories", bounds(mesh, {1, 0, 0}).width());
                row("places", labels[i], detail, seed, phase, "head assembly bounds", "head extent including neck and accessories", bounds(mesh, {0, 0, 1}).width());
                row("places", labels[i], detail, seed, phase, "rig reference", "arm root span", anchors.shoulder[1].x-anchors.shoulder[0].x);
                const auto leftElbow=anchors.elbow[0],rightElbow=anchors.elbow[1];
                row("places",labels[i],detail,seed,phase,"rig reference","elbow centre span",std::abs(rightElbow.x-leftElbow.x));
                if (detail>1) {
                    row("places", labels[i], detail, seed, phase, "bare cranium ring excluding ears and headwear", "cranial maximum breadth",
                        .170*(.922+.101*unit(seed+666u))*scale);
                    row("places", labels[i], detail, seed, phase, "bare crown and chin stations", "cranial height", .2225*scale);
                }
            }
        }
    }
    struct Plate { const char* label; int type; uint32_t seed; double phase; Kit kit; Gesture pose; };
    const Plate plates[] = {
        {"rainy-touchline-1", 41, 5474, .44, spectatorKit(5474,true), {FoldArms,.44}},
        {"rainy-touchline-2", 41, 7355, .763, spectatorKit(7355,true), {FoldArms,.763}},
        {"village-volunteer-1", 46, 6089, .44, volunteerKit(6089), {Scorecard,.44}},
        {"football-striker-1", 35, 4736, .591, homeKits[4736%std::size(homeKits)], {Kick,.591,1.,true}},
    };
    for (const auto& plate : plates) {
        Mesh mesh;
        Shape shape{mesh, Frame{{}}};
        workshow::character(shape, plate.type, plate.seed, plate.phase, 2);
        const double scale = figureScale(plate.kit, plate.seed);
        const auto anchors = fittedPose(plate.pose, plate.phase*5.46, plate.seed, fitFor(plate.kit,plate.seed));
        figureMetrics("outside plate", plate.label, 2, plate.seed, plate.phase, mesh, {1,0,0},
                      anchors.chest.z-.05*scale, anchors.hip.z, scale);
    }
    for (auto [machine, seed, phase] : std::initializer_list<std::tuple<const char*,uint32_t,double>>{
            {"compact-forklift-1",3922,.46}, {"compact-forklift-2",5803,.936},
            {"tracked-carrier-1",2041,.44}, {"tracked-carrier-2",3922,.916}}) {
        Mesh mesh;
        Shape shape{mesh, Frame{{}}};
        constexpr double scale=.91;
        const auto anchors = pose({CabDrive,phase}, phase*1.17, seed, scale);
        auto sample = workshow::machinery::Motion{};
        sample.staffed=true;
        sample.phase=phase;
        for (int machineDetail : {1,2}) {
            mesh.clear();
            workshow::machinery::machineDriver(shape, {0,0,.43}, seed, sample, machineDetail);
            figureMetrics("staffed driver with gallery seed", machine, machineDetail, seed, phase, mesh, {1,0,0},
                          anchors.chest.z-.05*scale, anchors.hip.z, scale);
        }
    }
}

void trails(const char* resources) {
    launchview::Wardrobe wardrobeAsset;
    if (resources && !wardrobeAsset.load(resources)) throw std::runtime_error("unable to load trail wardrobe");
    using namespace trailfit;
    const Role roles[] = {Summer, Rambler, Expedition, RainShell, Summit, Poles, DogWalk, Runner, Junior};
    const uint32_t seeds[] = {1267u, 9143u, 2157u, 675u, 1943u, 7194u, 742u, 1130u, 853u};
    const double phases[] = {.16, .25, .29, .33, .58, .40, .23, .49, .58};
    for (int j = 0; j < int(std::size(roles)); j++) {
        const auto role = roles[j];
        const auto seed = seeds[j];
        const auto id = int(seed & 0x00ffffffu);
        const auto profile = wardrobe(seed, role);
        const double size = profile.stature, speed = role == Runner ? 2.83 : 1.24;
        auto pace = role == Runner ? runPace(0., speed, size, seed) : pathmotion::pace(0., speed, size, int(seed));
        pace.phase = phases[j];
        const auto shoe = pathmotion::soles(nullptr, 0);
        auto solved = role == Runner ? jog(pace, 0., 0., {}, shoe) : pathmotion::walk(pace, 0., 0., {}, shoe);
        fitArms(solved.pose,proportions(profile,seed),role==Runner);
        auto shoulder = (solved.pose.arm[0].root.z + solved.pose.arm[1].root.z) * .5;
        for (int detail = 0; detail <= 2; detail++) {
            Mesh mesh;
            Body body{mesh, {}, {float(size), 0, 0}, {0, float(size), 0}, {0, 0, float(size)}};
            body.walker(pace, id, 0., 0., 0., detail==2?11.: detail==1?81.:271., {}, nullptr, nullptr, &profile, nullptr, role==Runner);
            const auto label = trailshow::walks[j].id;
            figureMetrics("trail", label, detail, seed, pace.phase, mesh, {1, 0, 0}, shoulder * size, solved.pose.hip.z * size, size);
            const double span = std::abs(solved.pose.arm[0].root.x - solved.pose.arm[1].root.x) * size;
            row("trail", label, detail, seed, pace.phase, "rig reference", "arm root span", span);
            if (detail==2 && wardrobeAsset.ready && !profile.shorts && !profile.shortSleeve &&
                !profile.waxed && !profile.hood && profile.role!=Runner && profile.role!=Junior) {
                Mesh scanned;
                Body scannedBody{scanned, {}, {float(size), 0, 0}, {0, float(size), 0}, {0, 0, float(size)}};
                scannedBody.walker(pace,id,0.,0.,0.,11.,{},&wardrobeAsset,nullptr,&profile);
                figureMetrics("trail scanned",label,detail,seed,pace.phase,scanned,{1,0,0},shoulder*size,solved.pose.hip.z*size,size);
            }
            mesh.clear();
            if (detail) {
                body.oval(airside::point(solved.pose.hip)-up*.026f,{proportions(profile,seed).pelvis,.121f*proportions(profile,seed).leg,.102f},profile.trousers,detail>1?9:6);
                row("trail", label, detail, seed, pace.phase, "isolated pelvis clothing", "pelvis maximum breadth", bounds(mesh, {1,0,0}).width());
                mesh.clear();
                auto actor = body.character(int(seedOf(id)%192331u), detail==2);
                body.trailFace(actor, solved.pose, profile, seedOf(id));
                row("trail", label, detail, seed, pace.phase, "face part bounds", "face part width", bounds(mesh, {1, 0, 0}).width());
            }
        }
    }
}

void riders() {
    using namespace groundfleet::riders;
    for (int i = 0; i < Count; i++) for (int detail = 0; detail <= 3; detail++) {
        Pair model(i, detail), helmet(i, detail);
        if (detail) model.rider(); else model.distant();
        helmet.helmet();
        const auto label = model.a.key;
        const auto& mesh = model.parts;
        auto across = V{0, 1, 0};
        row("ride", label, detail, 0, 0., "triangle projected band", "upper shoulder breadth",
            slice(mesh, across, model.shoulder.z-.045, model.shoulder.z+.05).width(), model.shoulder.z-.045, model.shoulder.z+.05);
        Pair full(i, detail);
        full.build();
        if (full.cycle) full.legs(0.);
        row("ride", label, detail, 0, 0., "complete mounted model bounds", "road to top", bounds(full.parts, {0,0,1}).hi);
        row("ride", label, detail, 0, 0., "bare hip dome before limbs and cargo", "nominal hip width", (detail?.304:.330)*model.frame);
        row("ride", label, detail, 0, 0., "head assembly bounds", "head width including accessories", bounds(helmet.parts, across).width());
        row("ride", label, detail, 0, 0., "head assembly bounds", "head height including accessories", bounds(helmet.parts, {0, 0, 1}).width());
        const auto solved=model.arm(1.);
        const auto start=solved.shoulder,wrist=solved.wrist,elbow=solved.elbow;
        const auto side=start.y;
        const auto angle = [](V a, V b) { return 180. - std::acos(std::clamp(a.unit().dot(b.unit()), -1., 1.))*180./M_PI; };
        row("ride", label, detail, 0, 0., "rig reference", "arm root span", side * 2.);
        row("ride", label, detail, 0, 0., "rig reference degrees", "elbow flexion", angle(start-elbow, wrist-elbow));
        row("ride", label, detail, 0, 0., "rig reference degrees", "torso angle from horizontal", 90. - model.lean * 180. / M_PI);
        if (model.cycle) {
            for (double phase : {0., .25, .50, .75}) {
                const auto k=model.leg(2.*M_PI*phase,1.);
                row("ride", label, detail, 0, phase, "rig reference degrees", "knee flexion", angle(k.hip-k.knee,k.ankle-k.knee));
            }
        }
    }
}

void boats() {
    using namespace activity::water;
    using namespace activity::water::craft;
    for (const uint32_t seed : {17u, 280u}) {
        for (double distance : {0., 46., 110.}) {
            Mesh mesh;
            Vessel boat{mesh, {}, {1,0,0}, {0,1,0}, {0,0,1}, 5.7, 2.4, distance, 0., 0., 0., .72, seed, true, livery[0], 1., true};
            for (auto wear : {Wear::Day, Wear::FloatVest, Wear::Work, Wear::Rescue}) {
                const char* labels[] = {"day", "float-vest", "deck-work", "rescue"};
                for (bool sit : {false,true}) {
                    mesh.clear();
                    const auto pose = sit ? sitting({},0.,wear) : standing({},0.,wear);
                    const auto fit = .92 + .15 * grain(seed + 313u + 17u);
                    figure(boat, pose, 0);
                    auto label = std::string(labels[int(wear)]) + (sit?"-seated":"-standing");
                    figureMetrics("boat figure", label, int(distance), seed, 0., mesh, {0,1,0}, pose.hip.z+.432*fit+.023, pose.hip.z);
                    row("boat figure", label, int(distance), seed, 0., "rig reference", "arm root span", .354);
                }
            }
            for (bool sit : {false,true}) {
                mesh.clear();
                boat.helm({}, sit, 0., 0);
                const double fit = .91+.12*grain(seed+1u), hip = sit?.39:.66;
                figureMetrics("boat helm", sit?"seated":"standing", int(distance), seed, 0., mesh, {0,1,0}, hip+.52*fit-.067, hip);
                row("boat helm", sit?"seated":"standing", int(distance), seed, 0., "rig reference", "arm root span", .340);
            }
        }
    }
}

void pilots() {
    for (bool phones : {false, true}) {
        Mesh mesh;
        airside::Shape shape{mesh, airside::Frame{{}}};
        airside::seated(shape, {0,0,0}, 0., phones);
        const auto label = phones?"powered-aircraft headset":"stationary glider";
        const auto shoulder=-.103-.087-.046, hip=-.103-.087-.356;
        figureMetrics("nearby pilot", label, 0, 0, 0., mesh, {1,0,0}, shoulder, hip);
        row("nearby pilot",label,0,0,0.,"rig reference","arm root span",.312);
        row("nearby pilot",label,0,0,0.,"head region bounds","head width including accessories",
            slice(mesh,{1,0,0},-.08,.25).width(),-.08,.25);
    }
    cockpit::Linkage link{};
    const PilotMotion motion{};
    link.pilotPose(motion);
    cockpit::Part sleeves;
    double shoulder=0.;
    Extent centres;
    for (int side : {-1,1}) {
        const auto hand=cockpit::pilot::hand(side,link,motion);
        const auto arm=cockpit::pilot::solve(side,hand);
        shoulder+=arm.shoulder.z*.5;
        centres.add(arm.shoulder.x);
        cockpit::pilot::sleeve(sleeves,arm);
    }
    row("first-person pilot","neutral sleeves",0,0,0.,"rig reference","arm root span",centres.width());
    row("first-person pilot","neutral sleeves",0,0,0.,"triangle projected band","upper shoulder breadth",
        slice(sleeves.mesh,{1,0,0},shoulder-.045,shoulder+.05).width(),shoulder-.045,shoulder+.05);
    row("first-person pilot","neutral sleeves",0,0,0.,"sleeves assembly bounds","sleeves maximum breadth",bounds(sleeves.mesh,{1,0,0}).width());
}

void crew(const char* resources) {
    launchview::Wardrobe wardrobe;
    const bool loaded = resources && wardrobe.load(resources);
    if (resources && !loaded) throw std::runtime_error("unable to load CrewModels.bin and CrewAtlas.png");
    for (int id : {0,2,4,8,11,13,16}) {
        auto pose = launchview::waiting(id);
        const auto kit = launchview::clubKit(id);
        const double shoulder = (pose.arm[1].root.z + pose.arm[0].root.z) * .5;
        for (int detail = 0; detail <= (loaded?2:1); detail++) {
            Mesh mesh;
            airside::Shape shape{mesh, airside::Frame{{}}};
            launchview::Crew actor{shape, kit.style, true};
            if (detail==0) launchview::distant(actor, pose, kit);
            if (detail==1) launchview::uniform(actor, pose, kit, true);
            if (detail==2) wardrobe.portrait(actor, pose, kit);
            const auto name = std::to_string(id);
            figureMetrics("crew waiting", name, detail, id, 0., mesh, {1,0,0}, shoulder, pose.hip.z);
            row("crew waiting", name, detail, id, 0., "rig reference", "arm root span", std::abs(pose.arm[1].root.x-pose.arm[0].root.x));
            if (detail==2) {
                const auto index = wardrobe.modelIndex(kit);
                row("crew waiting", name, detail, id, 0., "asset model index", "wardrobe index", index);
                row("crew waiting", name, detail, id, 0., "asset bind reference", "bind arm root span", 2*wardrobe.models[index].bind[3].x);
            }
        }
    }
}
}

int main(int argc, char** argv) {
    if (argc > 2) return 1;
    std::cout << "subject,variant,detail,seed,phase,method,metric,value,slice_low_m,slice_high_m\n"
              << std::fixed << std::setprecision(6);
    survey::places();
    survey::trails(argc == 2 ? argv[1] : nullptr);
    survey::riders();
    survey::boats();
    survey::pilots();
    survey::crew(argc == 2 ? argv[1] : nullptr);
}
