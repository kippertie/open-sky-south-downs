# Grazing animals

The national file supplies candidate groups and feet positions, with a shared turnout value and stable local variations. These are scenery, not a census of particular farms or sightings. The clock chooses which groups are out, the age of young animals, stance and the occasional step. Measurements below describe the simulator. Reference heights and identifying features guide the shapes and colours. No photographs or third-party mesh data are distributed.

## Deer

The British Deer Society’s [identification guide](https://bds.org.uk/information-advice/about-deer/deer-species/identify/) and [antler cycles](https://bds.org.uk/information-advice/about-deer/deer-species/deer-antler-cycles/) inform the species and seasonal differences. The models draw on the individual species guides below. Height ranges are working targets at the shoulder, in metres. Birth windows and growth curves are approximations. The age of each cohort wraps with the simulation year. The young use a shorter back and jaw, higher belly, proportionally bigger ears and a smaller head-to-hoof distance. The first month covers approximately 43–57% of adult height.

| Animal | Adult height | Distinguishing features retained |
| --- | --- | --- |
| [Red](https://bds.org.uk/information-advice/about-deer/deer-species/red-deer/) | 0.92–1.36 | Broad neck on a stag, branched crown, buff rump |
| [Roe](https://bds.org.uk/information-advice/about-deer/deer-species/roe-deer/) | 0.61–0.75 | Narrow waist, pale muzzle, distinct white rump, short three-point antlers |
| [Fallow](https://bds.org.uk/information-advice/about-deer/deer-species/fallow-deer/) | 0.74–0.95 | Flattened palms, dark border to the rump and stripe along a long tail |
| [Sika](https://bds.org.uk/information-advice/about-deer/deer-species/sika-deer/) | 0.57–0.95 | Shorter tail, white hock marks, compact antlers and a faint summer pattern |
| [Muntjac](https://bds.org.uk/information-advice/about-deer/deer-species/muntjac-deer/) | 0.44–0.52 | High hindquarters, dark brow ridges, short tusks, births throughout the year |
| [Water deer](https://bds.org.uk/information-advice/about-deer/deer-species/chinese-water-deer/) | 0.50–0.55 | Round ears, no defined white rump, upper canines on the buck and no antlers |

The close model shades the centre and edge of a spot separately on the same moving skin triangles. The two smallest models follow the same hip, knee, hoof and antler positions with reduced cross sections. The additional speck beyond the five inspected distances only serves subpixel herds. Detail switches are adjusted for field of view.

Run the checks from the root of the simulator source.

```sh
clang++ -std=c++17 -O3 -Isky/src activity/grazing/deercheck.cpp -o /tmp/atlas-deer-check
/tmp/atlas-deer-check
clang++ -std=c++17 -O3 -Isky/src activity/grazing/posecheck.cpp -o /tmp/atlas-graze-check
/tmp/atlas-graze-check
```

The deer check covers both sexes across the year, folds the legs and tests daylight poses on varying slopes. It tests normals, finite coordinates, height ranges, birth windows and contact. Use the gallery to inspect the five distance versions, particularly the June fawn, the pale rump and the change to an antler covered in velvet. The gallery fixes the pose for inspection. In flight the location, posture and season come from the field and clock.


## Cattle

Twelve profiles control the proportions of the back, head, ribs, chest and throat, as well as shoulder height. The presets are illustrations of typical cows with individual variation. They are not breeding limits. The comparison sources describe the dimensions, colours or distinguishing features that matter in silhouette.

- The [RBST breed profiles](https://www.rbst.org.uk/wp-content/uploads/2026/02/Breed-Profiles-Handbook.pdf#page=49), [Holstein UK type classification](https://ukcows.com/HolsteinUK/publicweb/HealthWelfare/docs/Breeding%20for%20HW/Type%20Classification%20Service.pdf) and [Jersey type classification diagrams](https://jerseycanada.com/wp-content/uploads/2021/08/Jersey-Classification-2021-EN.pdf) inform the contrast between taller and lighter dairy types, the shape of the quarters and the attachment of the udder.
- The [comparative measurements of beef cows](https://aab.copernicus.org/articles/50/363/2007/aab-50-363-2007.pdf#page=5) and [Hereford study](https://agriacad.eu/ojs/index.php/bjah/article/view/183) supply broad size checks. Comparisons between countries and herds are indicative.
- The [Highland Cattle Society](https://www.highlandcattlesociety.com/breed-standards) describes horn carriage, forelock, muzzle and heavy outer coat. The coat falls in continuous waves over both flanks. Individual strands are confined to the forelock, jaw and switch.
- The [Red Poll](https://www.rbst.org.uk/watchlist-breed/red-poll/) has a light switch. The contrasting belt on the [Belted Galloway](https://www.rbst.org.uk/watchlist-breed/belted-galloway/) varies in position and width.

The shoulder and hip cutouts stay stitched to their rims when an animal lies down. The far models take their neck arc, leg locations and markings from the same animal. At the last few pixels the coat colours are averaged. The detailed model also retains eye sockets, moving ears, tags, an upper lip and separate halves of the hoof.

Run the pose test with an optional inclusive range of coat indices, such as 8 to 19 for cattle. A support tolerance allows for small rounding and an uneven pasture. The runtime places each animal 12 mm below the support plane at unit scale.

```sh
clang++ -std=c++17 -O3 -Isky/src activity/grazing/pasturecheck.cpp -o /tmp/atlas-pasture-check
/tmp/atlas-pasture-check 8 19
```


## Horses and ponies

The [University of Minnesota’s conformation guide](https://extension.umn.edu/agriculture/animals-and-livestock/horse/conformation-of-the-horse) informs the balance of the withers, croup and length of the body. The [Fell Pony Society](https://www.fellponysociety.org.uk/about_breed.htm) and [RBST](https://www.rbst.org.uk/watchlist-breed/fell-pony/) inform the 1.32–1.42 m Fell preset and the extra mane and feather. The eight pasture subjects include colour variants, with dark points, dorsal stripe and patches informed by [UC Davis](https://vgl.vetmed.ucdavis.edu/resources/horse-coat-color) and the [equine identification guide](https://www.aphis.usda.gov/nvap/reference-guide/animal-identification/equine). Markings are cosmetic.

Two curves carry the crest and throat from withers and brisket to the head. The mane lies on the moving surface so it follows a lowering neck. Positions of the four legs follow successive quarter phases, with separate knee and hock action, and a raised hoof while swinging. The pasture clock keeps the horse within the local grazing circle. A mounted horse on a bridleway uses a longer, distance-driven stride.


## Sheep and goats

Eight sheep profiles share an articulated shoulder, breast and neck. The [Scottish Blackface](https://www.sbbu.org/breed-description-and-standard) has a long fleece and a horn curling outwards from the crown. The [Herdwick](https://www.rbst.org.uk/watchlist-breed/herdwick/) informed the grey hill sheep, whose dark lambs lighten through their first summer. Two goat profiles take cues from the [British Goat Society](https://www.britishgoatsociety.com/about-us/breeds-of-goats/), with a more upright tail, shorter coat and a backward sweep to the horns. These features vary individually. The profiles describe plausible animals and have no connection to a particular keeper.

Shearing dates vary between flocks. The wool regrows across the animal as the season progresses. The two closest models share a curved surface and the finest one adds locks of wool directly into its flanks. Horn sections follow changes of direction all the way round the curl without open seams. Smaller models keep the back, foot and head positions, with a broad colour patch taking the place of the farm mark. There is a separate 12-triangle body for flocks below a few pixels.

Run the pasture test with no range for all 30 livestock presets. The six species of deer have their own test in `deercheck.cpp`. `posecheck.cpp` exercises animation and estimates construction cost. The checks run on synthetic ground slopes with known foot support. They complement inspection of actual herds placed on terrain.

