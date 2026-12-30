// All lengths are fractions of unbanked tip-to-tip span. Projected distances
// run from the line through the shoulder joints to the eye, from the eye
// to the bill tip, to the tail tip, and to the root of the tail. A flying
// heron draws most of the neck into a loop over its breast.
enum class WingPlan : unsigned char {
    Fingered, Broad, Carrion, Falcon, Gull, Gannet, Goose, Duck, Sparrow,
    Pigeon, Swallow, Wader, Heron, Osprey, Lapwing, Swift, Game, Tern, Auk,
    Cormorant, Harrier, Roller
};
struct BirdPlan {
    double eye,reach,aft,rump,half,skull,fan;
    WingPlan plan;
};
inline constexpr BirdPlan birdPlans[]={
    {.101,.037,.219,.111,.035,.024,.068,WingPlan::Fingered}, // red kite
    {.125,.049,.266,.142,.049,.035,.102,WingPlan::Broad}, // buzzard
    {.140,.089,.247,.148,.046,.036,.087,WingPlan::Carrion}, // raven
    {.119,.054,.271,.146,.043,.033,.063,WingPlan::Falcon}, // kestrel
    {.154,.082,.172,.124,.049,.035,.083,WingPlan::Gull},
    {.176,.115,.205,.125,.042,.030,.065,WingPlan::Gannet},
    {.213,.053,.174,.133,.058,.035,.072,WingPlan::Goose},
    {.244,.061,.181,.147,.062,.041,.076,WingPlan::Goose}, // brent
    {.189,.086,.248,.168,.060,.046,.068,WingPlan::Sparrow},
    {.18,.069,.281,.179,.066,.044,.091,WingPlan::Pigeon},
    {.142,.048,.347,.132,.043,.033,.084,WingPlan::Swallow},
    {.155,.142,.205,.142,.057,.037,.079,WingPlan::Wader},
    {.141,.119,.183,.128,.042,.026,.071,WingPlan::Heron},
    {.168,.13,.196,.14,.044,.029,.073,WingPlan::Heron},
    {.397,.055,.211,.153,.066,.021,.073,WingPlan::Goose}, // mute swan has a dedicated neck
    {.250,.069,.201,.158,.067,.040,.081,WingPlan::Goose},
    {.242,.084,.263,.182,.068,.047,.081,WingPlan::Duck},
    {.114,.041,.196,.104,.039,.029,.073,WingPlan::Osprey},
    {.117,.044,.194,.119,.047,.031,.078,WingPlan::Lapwing},
    {.184,.196,.216,.139,.055,.036,.072,WingPlan::Wader},
    {.107,.039,.232,.129,.034,.027,.050,WingPlan::Swift},
    {.144,.057,.236,.146,.052,.04,.071,WingPlan::Swallow},
    {.154,.086,.281,.176,.061,.043,.092,WingPlan::Carrion},
    {.133,.096,.252,.157,.054,.039,.082,WingPlan::Carrion},
    {.174,.077,.543,.174,.067,.046,.064,WingPlan::Carrion},
    {.219,.077,.729,.213,.087,.047,.078,WingPlan::Game},
    {.129,.071,.236,.121,.038,.031,.079,WingPlan::Tern},
    {.143,.047,.228,.141,.053,.038,.082,WingPlan::Falcon},
    {.113,.057,.228,.129,.045,.032,.081,WingPlan::Broad},
    {.127,.051,.266,.130,.043,.033,.072,WingPlan::Harrier},
    {.12,.052,.287,.128,.041,.033,.075,WingPlan::Harrier},
    {.188,.111,.205,.166,.074,.061,.057,WingPlan::Auk}, // puffin
    {.242,.104,.264,.211,.069,.044,.067,WingPlan::Auk}, // guillemot
    {.267,.082,.264,.173,.055,.029,.068,WingPlan::Cormorant},
    {.159,.067,.180,.128,.049,.034,.080,WingPlan::Gull},
    {.211,.078,.317,.221,.087,.048,.095,WingPlan::Game},
    {.219,.192,.228,.168,.078,.058,.053,WingPlan::Roller},
    {.177,.079,.265,.17,.063,.051,.066,WingPlan::Sparrow},
    {.177,.076,.373,.184,.074,.045,.079,WingPlan::Carrion}
};
static_assert(sizeof(birdPlans)/sizeof(BirdPlan)==SpeciesCount);

// Positions of leading edge and full chord on six sections across the
// open half-wing. At a slotted tip the last two sections guide the free
// primaries. The shaft pattern and the number of clear slots vary.
struct WingSections {
    double edge[6],width[6];
    int slots;
};
inline constexpr WingSections spanSections[]={
  //     root  elbow   wrist   palm    hand    tip     root   elbow  wrist  palm   hand   tip
    {{ .058, .044, .072, .061, .040, .006},{ .129, .140, .144, .139, .124, .004},6}, // kite
    {{ .076, .054, .076, .072, .061, .021},{ .174, .182, .184, .169, .151, .005},6}, // buzzard, eagle
    {{ .064, .043, .068, .061, .033,-.023},{ .145, .155, .158, .142, .111, .004},5},
    {{ .069, .061, .098, .087, .044,-.032},{ .131, .128, .126, .113, .070, .003},0},
    {{ .071, .060, .091, .089, .062, .001},{ .127, .120, .102, .091, .063, .002},0},
    {{ .056, .049, .066, .060, .034,-.027},{ .102, .095, .083, .069, .049, .002},0},
    {{ .074, .048, .077, .078, .063, .016},{ .154, .158, .151, .136, .093, .004},5},
    {{ .089, .072, .098, .103, .075,-.024},{ .178, .173, .148, .128, .093, .004},0},
    {{ .079, .069, .100, .106, .080,-.022},{ .167, .173, .172, .154, .117, .004},0},
    {{ .090, .069, .099, .094, .070,-.021},{ .179, .182, .166, .158, .122, .004},0},
    {{ .053, .041, .066, .061, .020,-.080},{ .103, .111, .102, .087, .061, .002},0},
    {{ .071, .059, .087, .089, .061,-.012},{ .145, .148, .141, .119, .077, .003},0},
    {{ .059, .048, .069, .076, .064, .029},{ .153, .167, .159, .153, .120, .004},6},
    {{ .051, .038, .092, .078, .052,-.011},{ .124, .131, .132, .121, .096, .004},5},
    {{ .078, .062, .083, .105, .099, .036},{ .170, .178, .202, .209, .175, .009},0},
    {{ .044, .032, .039, .018,-.017,-.107},{ .077, .081, .079, .066, .048, .001},0},
    {{ .109, .086, .110, .117, .101, .034},{ .202, .218, .225, .221, .176, .010},0},
    {{ .056, .045, .072, .066, .031,-.045},{ .099, .095, .088, .076, .052, .001},0},
    {{ .078, .061, .097, .114, .086, .007},{ .154, .156, .148, .128, .083, .004},0},
    {{ .070, .046, .071, .070, .057, .002},{ .132, .132, .124, .111, .093, .005},4},
    {{ .061, .050, .080, .070, .047, .011},{ .141, .152, .148, .138, .104, .004},5},
    {{ .100, .094, .128, .126, .101, .027},{ .179, .192, .182, .172, .117, .006},0}
};
static_assert(sizeof(spanSections)/sizeof(WingSections)==int(WingPlan::Roller)+1);

