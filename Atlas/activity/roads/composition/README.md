# British road fleet appearance

[fleet-uk.json](fleet-uk.json) records licensed UK stock, Great Britain road traffic by vehicle class, and paint colours counted in British MOT tests. The licensing release covers the end of June 2026. The traffic and MOT data cover 2025. These sources measure different populations. Use the existing local road counts to control how many broad vehicle classes pass a location, and the stock and MOT results to guide their appearance.

## Paint colours in use

| Recorded colour | Passenger cars, April | Passenger cars, October | Motorcycles, April | Motorcycles, October |
| --- | ---: | ---: | ---: | ---: |
| Black | 19.76% | 19.89% | 27.52% | 27.75% |
| Grey | 18.28% | 17.96% | 7.33% | 8.29% |
| White | 16.48% | 16.30% | 11.79% | 12.63% |
| Blue | 16.44% | 16.40% | 13.73% | 13.42% |
| Silver | 13.17% | 13.68% | 6.78% | 6.66% |
| Red | 10.62% | 10.57% | 16.88% | 16.72% |
| Green | 1.41% | 1.39% | 5.32% | 4.71% |
| Orange | 0.91% | 0.85% | 3.87% | 3.90% |

The passenger-car proxy uses 1.74 million matched vehicles in April and 2.33 million in October. The largest car colour difference between months was 0.51 percentage points. The test sample excludes most vehicles under three years old and vehicles exempt from MOTs. Grey accounted for 26.49% of April matched cars first used in 2022, compared with 18.28% across all matched car ages. Mileage, local area, age and unclassified make/model matches introduce additional uncertainty. The SMMT result for the full 2025 passenger-car stock is an independent check and puts black at 20.3% and black, grey and blue combined at 55.5%, versus 54.48% in the April MOT proxy. Its proprietary dataset was not used to derive the JSON. [DVSA anonymised MOT dataset](https://open.data.dvsa.gov.uk/mot-anonymised/index.html), [DVSA MOT classes](https://www.gov.uk/guidance/mot-testing-guide/a-introduction), [SMMT 2025 stock release](https://www.smmt.co.uk/one-in-22-vehicles-now-zero-emission-as-uk-fleet-reaches-record-high/).

White made up 69.4–70.1% of class 7 goods vehicle tests in the two months. It made up 38.8–39.5% of the matched LGVs tested in class 4, which includes small vans and dual-purpose vehicles. These provide two paint references for different classes of vehicles. A unified van palette depends on the proportions chosen for the van silhouettes. [DVSA MOT classes](https://www.gov.uk/guidance/mot-testing-guide/a-introduction).

Each month independently keeps the first eligible row in file order per anonymous vehicle ID. Eligible rows are completed normal tests, including passes with immediate rectification. Four malformed records per month were skipped. Motorcycles use classes 1 and 2. Goods vehicles over 3 tonnes and up to 3.5 tonnes use class 7. Class 4 also contains motor caravans and light vans, so the code matches makes and variants to DfT licensed stock in Q2 2025, allowing generic model name as a fallback when an exact variant is absent. A body group must account for at least 99% of the matched licensed vehicles. The car join accounts for 71.9% and 73.3% of all valid class 4 vehicles in April and October. Unmatched class 4 vehicles are retained as a separate April aggregate. The anonymised test IDs and location fields are absent from the output. [DfT licensing data files](https://www.gov.uk/government/statistical-data-sets/vehicle-licensing-statistics-data-files).

## Body styles and vehicle types

DfT's published stock file groups vehicles into six broad types and supplies the make and model. Its body field cannot directly tell an estate from a saloon. [model-shapes.csv](model-shapes.csv) is a manual mapping of 242 common DfT generic model families to typical silhouettes. It covers 90.2% of licensed cars. A model family may contain several generations or body styles. Mixed families stay visible in the JSON and are useful for setting approximate silhouette weights.

| Selected model-family shares | Licensed UK cars, Q2 2026 |
| --- | ---: |
| SUV/crossover family | 29.0% |
| Mixed SUV and other variants | 3.0% |
| Hatchback family | 24.8% |
| Mixed hatchback and other variants | 17.8% |
| Mixed saloon, estate or liftback families | 9.1% |
| MPV / people carrier | 3.2% |
| Sports coupé or convertible family | 1.2% |
| Unmapped families | 9.8% |

The omitted rows comprise typical estate, typical saloon and other mixed families. For example, the Ford Focus family includes both hatchbacks and estates, and the BMW 3 Series figures include saloons and estates. SMMT publishes supermini, lower medium and dual-purpose market segments, which draw their boundaries differently from these silhouettes. [DfT licensing definitions](https://www.gov.uk/government/publications/vehicles-statistics-information/vehicle-licensing-statistics-notes-and-definitions), [DfT-hosted review of available UK body-style evidence](https://assets.publishing.service.gov.uk/media/692db926b3b9afff34e96311/fire-safety-open-sided-car-parks.pdf#page=22), [SMMT 2025 stock release](https://www.smmt.co.uk/one-in-22-vehicles-now-zero-emission-as-uk-fleet-reaches-record-high/).

Named pickup families contribute 513,449 vehicles, or 10.36% of the 4,958,081 licensing records classed as LGV. The total is a subset of licensed LGVs and omits ambiguous utility model families. DfT roadside counting classifies pickups with light vans. [DfT licensing data files](https://www.gov.uk/government/statistical-data-sets/vehicle-licensing-statistics-data-files), [DfT traffic vehicle definitions](https://roadtraffic.dft.gov.uk/about#vehicle-definitions).

In June 2026 the UK had 1,485,895 licensed road-using motorcycles, including scooters and mopeds. Annual mileage provides a better scale for moving traffic. Motorcycles and scooters made up about 0.9% of all GB motor miles in 2025, from about 0.3% on motorways to 1.6% on minor urban roads. The extracted TRA0104 breakdown includes all eight road groups. It divides the five classes by their sum so their weights add to one despite rounding in the published billion-mile figures. [DfT June 2026 licensing release](https://www.gov.uk/government/statistics/vehicle-licensing-statistics-april-to-june-2026/vehicle-licensing-statistics-april-to-june-2026), [DfT TRA0104](https://www.gov.uk/government/statistical-data-sets/road-traffic-estimates-tra).

DfT counted 55,758 licensed road-using vehicles over 3.5 tonnes classified as Motor Home/Caravan in the UK at the end of 2025. Of these, 37,704 were over 3.5 to 4.25 tonnes and 17,213 were over 4.25 to 7.5 tonnes. The main licensing file identifies 16,789 Volkswagen California and Grand California vehicles across all classes in June 2026. These figures overlap and cover different slices of the motorhome fleet. Some converted campervans retain their original external body classification. The 2026 DVLA disclosure log identifies a broader response on licensed and SORN motorhome body types under FOIR13659, but publishes only the request summary. A Gwynedd Council report quotes 357,000 registered UK motorhomes including 68,000 SORN in June 2020, an older reference point. [DfT df_VEH0520](https://www.gov.uk/government/statistical-data-sets/vehicle-licensing-statistics-data-files#heavy-goods-vehicles), [DVLA conversion guidance](https://www.gov.uk/government/publications/converting-a-vehicle-into-a-motor-caravan), [DVLA disclosure log](https://www.gov.uk/csv-preview/6af5a21dcc0dbfec767a508f/dvla-foi-and-eir-disclosure-log-july-to-september-2026.csv), [Gwynedd Council report](https://democracy.gwynedd.llyw.cymru/documents/s31864/Appendix%201.pdf#page=2).

## Recreate the summary

The source URLs in the JSON identify both licensing tables, the traffic workbook and the MOT archive. The MOT ZIP is 4.84 GB. The April and October members are stored uncompressed, so their exact payloads can be read independently. The byte ranges below apply to the DVSA 2025 archive published June 2026 with ETag `56919f063c38796f30118731d4794d09-282`. The script checks each complete monthly payload against its CRC32 from the ZIP directory and records SHA-256 hashes. The output uses standard Python without external packages.

From the workspace root, download the two licensing CSVs and TRA0104 ODS to the check directory. Retrieve April to disk and stream in October to stay within 500 MB of scratch storage.

```sh
S="work/moving/atlas/activity/roads/composition"
D="work/moving/check/roads/composition"
MOT="https://edh-dvsa-data-gov-uk-files-prod.s3.eu-west-1.amazonaws.com/dft_test_result_extracts_2025.zip"
mkdir -p "$D"
curl -fsS -o "$D/df_VEH0120_UK.csv" https://assets.publishing.service.gov.uk/media/6aad4b12086ce7c57b8186f3/df_VEH0120_UK.csv
curl -fsS -o "$D/df_VEH0520.csv" https://assets.publishing.service.gov.uk/media/69ef3f04ed93f72cf816340e/df_VEH0520.csv
curl -fsS -o "$D/tra0104.ods" https://assets.publishing.service.gov.uk/media/6a0b7be9f7c2e79c33db9143/tra0104-miles-by-vehicle-and-road-type.ods
curl -fsS --max-filesize 366000000 --range 1290393687-1655560639 -o "$D/mot-202504.csv" "$MOT"
set -o pipefail
curl -fsS --max-filesize 468000000 --range 3663989082-4131062342 "$MOT" |
  work/env/bin/python "$S/derive.py" "$D/df_VEH0120_UK.csv" "$D/tra0104.ods" \
    "$D/mot-202504.csv" 2025-04 "$D/fleet-uk.json" \
    --heavy-licensing-csv "$D/df_VEH0520.csv" --cross-check - 2025-10
cmp "$D/fleet-uk.json" "$S/fleet-uk.json"
```

Contains public sector information from DfT, DVLA and DVSA licensed under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/). [DVSA dataset licensing record](https://www.data.gov.uk/dataset/c63fca52-ae4c-4b75-bab5-8b4735e1a4c9/anonymised-mot-tests-and-results), [GOV.UK copyright terms](https://www.gov.uk/help/terms-conditions).

### Checking proportions at road level

The fleet consists of original generic models. Its profiles and colours are picked separately. A nominal tyre size provides a useful check before designing a wheel arch. For example 205/55 R16 gives 406.4 mm of rim plus two 112.75 mm sidewalls, for an unloaded diameter of 631.9 mm. The apparent size in a photograph can still be wrong if the door, wheel opening, beltline or bright part of the rim is misplaced. Wheelbase and overhang are useful independent comparisons.

| Family | Proportional reference |
|---|---|
| Modern hatch | Compare a 4.282 × 1.789 × 1.483 m body and 2.620 m wheelbase with the [Volkswagen Golf UK dimensions](https://www.volkswagen.co.uk/en/new/golf.html/__layer/layers/content_slider/new/golf/golf_2024/IDA/master.layer/__ui/technical-data.app). The nominal diameter changes by about 2 mm when moving from 205/55 R16 to 225/45 R17. |
| Short panel van | A 5.05 m overall length, 3.10 m wheelbase and 958 mm front overhang give the cab and load bay different proportions. [Ford Transit Custom, UK body dimensions](https://www.ford.co.uk/content/dam/guxeu/uk/documents/brochures/commercial-vehicles/BRO-transit_custom_new.pdf#page=15) |
| Period models | Check the front axle position relative to the driver on a [T2 camper](https://www.vw-t2-bulli.de/de-dimensions.html) and the overhangs, upright panes and tyres on a [short or long utility four-wheel drive](https://autocatalogarchive.com/wp-content/uploads/2017/05/Land-Rover-Defender-1990-UK.pdf#page=28). |
| Naked motorcycle | A 1.45 m wheelbase, 810 mm saddle and 120/70 ZR17 and 180/55 ZR17 tyres correspond to rolling radii of roughly 300 and 315 mm. [Honda CB650R UK](https://www.honda.co.uk/motorcycles/range/street/cb650r/specifications-and-price.html) |
| Touring motorcycle | Compare roughly 1.5 m between the axles, and the rider, pannier and screen positions with a tall [BMW R 1300 RT](https://www.bmw-motorrad.co.uk/en/models/tour/r1300rt/technicaldata.html). |
| Small scooter | Reference wheelbase 1.315 m, seat 763 mm, 130/70-13 rear tyre. [Honda PCX125 UK](https://www.honda.co.uk/motorcycles/range/scooter/pcx-125/specifications.html) |
| Bicycle | Modelled with individual tyre widths, frame reach, drop or straight bars and seat height. A [Trek 700c gravel bike](https://www.trekbikes.com/gb/en_GB/bikes/road-bikes/gravel-bikes/check-out/f/F226/check-out-sl-5/57827/) provides a comparison for the relationship between the tyre and frame. |

All surfaces are built in metres in the simulator. No photographs, logos, vehicle meshes or drawings from these sites ship in the model library.

### Repeatable inspections

Use C++17 with the simulator include directory and SOUTH_DOWNS_PILOT defined. Run the programs in activity/roads with zlib. The car profile check in cars.cpp, the material and sloping parking checks in parking.cpp and the cycling and motorcycling checks in riders.cpp use the production builders directly.

The small vehicle test exercises 14 profiles and 72 crank or steering poses at all four resolutions. A separate set of draws measures both wheel gaps against an inclined deck in camera coordinates and checks that the translucent contact shading follows the grade. The angle of lean is a bounded estimate from speed and signed curvature of the mapped line. Rider contacts are constrained to the saddle, grips and pedals. Frame size, cadence and jacket are synthetic. A real ride can involve getting out of the saddle and freewheeling, neither of which is inferred from the road geometry.


## Heavy vehicles

The commercial fleet uses 25 designs, including six tractor and trailer combinations. Axle locations, overall length, cab position and wheel sizes are specified in metres in `FreightSize.hpp`. The same data guide the wheel openings, contact shadows and the slope under the axle group. The trailer fits its own section of road and stays attached to the fifth wheel. On a perfectly straight road the nominal 13.491 m trailer and the 6.042 m tractor overlap by 3.008 m, giving a 16.525 m combination before trim.

These are original stylised vehicles. Their proportions borrow from the following dimensional references. Structural and colour combinations represent common work roles. The frequencies within each broad class are estimates, including construction and municipal vehicles. No operator artwork, maker badges or third-party meshes are used.

| Body | Scale and reference |
|---|---|
| Tractor | 3.901 m from the steering axle to the rear drive axle, with an intermediate lift axle and 1.062 m tyres. Compare the [FH 6×2 drawing](https://stpi.it.volvo.com/STPIFiles/Volvo/ModelRange/fh62tp3a_isr_engvt.pdf). |
| Trailer | Three axles spaced at 1.327 m and 1.064 m tyres. Compare [a UK haulage fleet](https://www.kingshaulage.co.uk/c/documents/Kings-Heavy-Haulage-Brochure.pdf) and [Spitzer tank dimensions](https://www.spitzer-silo.com/wp-content/uploads/2020/09/SPITZER-001547_Image_u_Fahrzeugbroschuere_ENG_AS.pdf). |
| Tip and mix | Two forward axles, two rear drive axles. A 9.728 m envelope with a lifting bed or drum. See the [FMX 8×4 tipper](https://www.volvotrucks.com.ua/content/dam/volvo-trucks/markets/ukraine/2024/volvo-fmx-8x4-wielton-20m3.pdf) and [Holcim mixer sizes](https://www.holcim.co.uk/products/ready-mix-concrete/small-load/mixer-truck-dimensions). |
| Box vans | 6.954 m long with a 3.954 m wheelbase, based on a [long chassis Luton](https://www.dawsongroupvans.co.uk/van/ford-transit-350-l4-diesel-rwd-2-0-ecoblue-130ps-leader-luton-curtainside-van-tl/). The [ambulance body](https://www.was-vehicles.com/fileadmin/user_upload/Dokumente/Produktdatenblaetter_gb/emergency_ambulance_type_B_A_E_SAS_design_gb.pdf) is wider than the cab and uses a longer wheelbase with less rear overhang. |
| Fire appliance | 8.15 m with a 4.4 m wheelbase. The cab takes a second row of seats. Compare the [Thames Valley design](https://www.pssmagazine.co.uk/thames-valley-fire-and-rescue-services-collaborate-on-next-generation-fire-engines/). |
| Service vehicles | The low-floor bus has a 0.862 m tyre and the taller bus a 0.958 m tyre. See the [Enviro200](https://www.alexander-dennis.com/buses/enviro200/) and [Enviro400](https://www.alexander-dennis.com/buses/enviro400/). The coach has 1.05 m tyres and a high floor over luggage lockers. Compare the [HD 12](https://eu.temsa.com/uk/products/detail/hd-12-rhd/191/292/0). |

Run `activity/roads/commercial.cpp` with the same flags as `cars.cpp` in the parent directory. It checks every selectable style, contact at each axle, paint, finite positions, slopes and banking, coupling on a bend, and triangle budgets at four ranges. It prints dimensions and costs as CSV. The reported length and wheel diameter are nominal. The height columns include fitted accessories and apply to the tractor alone on a combination.
