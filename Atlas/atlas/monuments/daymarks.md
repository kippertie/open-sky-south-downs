# Daymark shape notes

`daymarks.py` holds rough authoring measurements for selected existing
`towns.sqlite3` features. It adds no downloaded or copied geometry. The tuples
are visual cues for original models: heights are tower height above its local
base, radii also include hand fits for grouped station outlines, and
stripe positions are approximate fractions for model blocking. They are not
survey specifications. `None` avoids filling gaps with invented dimensions.
The light colors describe painted tower/body appearance, not the color of the
navigation beam. For mills, `0` sails means no current sails or no defensible
current count. In particular, Halnaker's sails are absent; do not draw a full
sail cross there.

## Coastal lights

Main source is [Trinity House's lighthouse directory](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels),
which gives tower height and station descriptions. Useful direct pages:

- [St Catherine's](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/st-catherines-lighthouse): 27 m, white octagonal tower. The Isle of Wight polygon w1115212248 and its annex are confirmed against 1 m surface returns. The Cornish light of a similar name has a separate location.
- [Hurst Point](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/hurst-point-lighthouse): 26 m high light tower; separate lower light is not the mapped feature used here.
- [Anvil Point](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/anvil-point-lighthouse): 12 m, local stone.
- [Portland Bill](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/portland-bill-lighthouse): 41 m. Trinity House calls out the distinctive red-and-white tower in [its daymark note](https://www.trinityhouse.co.uk/asset/3657/download?1568729870=).
- [Beachy Head](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/beachy-head-lighthouse): 33 m; tower is Cornish granite. The red/white daymark is documented by [Chance Heritage Trust](https://chanceht.org/lighthouse/beachy-head-lighthouse/); repainting and weathering mean the stripe colors are a rough visual cue.
- [Dungeness](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/dungeness-lighthouse): 43 m, 3.6 m diameter, black and white integral bands.
- [Start Point](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/start-point-lighthouse): 28 m; Trinity House describes the battlemented parapet.
- [Trevose Head](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/trevose-head): 27 m tower.
- [Godrevy](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/godrevy-lighthouse): white octagonal tower, 26 m; the navigation light moved to a nearby steel structure in 2012, so this is a daymark only.
- [Berry Head](https://www.trinityhouse.co.uk/about-us/trinity-house-faq): Trinity House identifies it as a very short, 5 m traditional-style light. Its useful model is the compact lantern building, not a tall shaft.
- [Happisburgh](https://happisburgh.org.uk/lighthouse/): 85 ft tower, white with three red bands.
- [Flamborough Head](https://historicengland.org.uk/images-books/photos/job/2K/29962): rendered brick with stone dressings, conical tower about 27 m high.
- [St Tudwal's](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/st-tudwals-lighthouse): 11 m.
- [South Stack](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/south-stack-lighthouse): 28 m.
- [Strumble Head](https://www.trinityhouse.co.uk/lighthouses-and-lightvessels/strumble-head-lighthouse): 17 m.
- [Flat Holm](https://cardiff.moderngov.co.uk/Data/Economy%20%26%20Culture%20Scrutiny%20Committee/20121101/Agenda/Report%20of%20the%20Flat%20Holm%20Operations%20Task%20and%20Finish%20Group%20%281.79M%29.pdf): council report gives a 30 m tower. The circular stone section follows [Cardiff Harbour Authority](https://app-cprd-cardiffharbour.azurewebsites.net/flat-holm-island/island-history/).

Bardsey Lighthouse is not present as a named lighthouse feature in the local
towns cache, so it has no key here. The nearby Lleyn cue is St Tudwal's; the
South Stack entry uses the existing Welsh-named `Goleudy Ynys Lawd` point.
No Needles entry is included, per the existing separate landmark treatment.

## Windmills

- [Halnaker](https://www.westsussex.gov.uk/leisure-recreation-and-community/places-to-visit-and-explore/halnaker-windmill/) is a tile-clad tower mill. Its sails are currently absent, so the model count is zero.
- [Oldland](https://historicengland.org.uk/listing/the-list/list-entry/1180643): post mill; four sweeps restored by 2007. The [mill trust history](https://www.oldlandwindmill.org.uk/newsite/mill-history/) confirms the four sweeps.
- [High Salvington](https://highsalvingtonwindmill.co.uk/history/technical-details/): post mill with one pair common and one pair spring-shutter sails; the mill's main post is 6.6 m. The restoration account describes an 11.5 m mill.
- [Jack and Jill](https://historicengland.org.uk/listing/the-list/list-entry/1354812): Historic England identifies Jack as the 1866 tower mill and Jill as the post mill. Jack's current sails are absent; Jill's current count is not encoded because the listed description does not provide one.
- [Bembridge](https://heritagerecords.nationaltrust.org.uk/HBSMR/MonRecord.aspx?skin=printerfriendly&uid=MNA155368): National Trust record gives a 38 ft stone tower and 32 ft base diameter. The [Trust's 2021 sweeps replacement note](https://www.nationaltrust.org.uk/visit/isle-of-wight/bembridge-windmill/replacing-bembridge-windmills-sweeps) confirms the restored sails.
- [Heckington](https://www.heckingtonwindmill.org.uk/history-of-the-windmill.html): the trust describes the distinctive eight-sailed tower mill. Its sails are retained, though the mill is currently not operating following storm damage.
- [Saxtead Green](https://historicengland.org.uk/education/schools-resources/educational-images/aerial-view-of-saxtead-green-post-mill-saxtead-suffolk-plb-k930298): Historic England identifies the post mill and its four-sail arrangement.
- [Cranbrook Union Mill](https://www.unionmill.org.uk/index.htm): the managing trust identifies it as a smock mill; its [mill-type guide](https://www.unionmill.org.uk/Type.htm) explains the form. Current sail count is left unknown.
- [Cley](https://cleywindmill.co.uk/the-mill/): the mill's own site documents sails and its landmark setting, but does not state a count, so the model count remains zero.
- [Pitstone](https://www.nationaltrust.org.uk/visit/oxfordshire-buckinghamshire-berkshire/pitstone-windmill?origin=search): National Trust describes the post mill and its restorable operating parts; four sails are also visible in the parish's guide.
- [Melin Llynon](https://cadwpublic-api.azurewebsites.net/reports/listedbuilding/FullReport?id=5265&lang=): Cadw describes a complete rendered three-storey tower mill. [Anglesey's visitor information](https://www.visitanglesey.co.uk/en-gb/explore/llynon-mill) notes restoration and return to operation; no height or current sail count is encoded.

- [Berney Arms](https://historicengland.org.uk/listing/heritage-gateway/results/record/0d636742-8028-4a8c-8b7c-e1f9aaf2d338/133775): Historic England gives 21.5 m, tarred red brick, tower form and four sweeps.
- [Chesterton](https://heritage.warwickshire.gov.uk/visit/chesterton-windmill): Warwickshire describes the unusual stone tower; the County Council [confirmed four replacement sails installed in April 2025](https://www.warwickshire.gov.uk/news/article/6127/sails-restoration-project-complete-at-iconic-local-landmark-chesterton-windmill).
For windmills without measurements in their public owner or heritage record,
the tower height remains `None`.
