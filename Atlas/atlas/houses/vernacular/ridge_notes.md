# Ridge and corridor vernacular cues

This companion adds 33 settlement-core entries around Clwyd and Eryri, Llŷn, the Cotswold edge, East Hampshire, West Berkshire, the Kennet/Wiltshire corridor, east Kent, Purbeck and the Isle of Wight. Seven records use local Eryri conservation-area appraisals; Clwyd entries include two local historic-landscape records plus an AONB regional guide; Shalden, Peasemore and Bethersden use local council/parish material; Little Chart Forstal has a local conservation-area appraisal; five Cotswold records use settlement statements/appraisals. The Llŷn, Isle of Wight, Dorset and North Wessex Downs entries reuse existing documented regional sources from `cues.py`, and are intentionally marked as regional priors.

## Source links and evidence

- [Abergwyngregyn Conservation Area Appraisal](https://eryri.gov.wales/wp-content/uploads/2022/09/3-Abergwyngregyn-CMP.pdf): local granite/fieldstone, render, slate, historical thatch.
- [Nant Peris Conservation Area Appraisal](https://eryri.gov.wales/wp-content/uploads/2022/09/13-Nant-Peris-CMP.pdf): stone, painted render, slate roofs.
- [Maentwrog Conservation Area Appraisal](https://eryri.gov.wales/wp-content/uploads/2022/09/14-Maentwrog-CMP.pdf): local igneous stone/schist, occasional former limewash, slate roofs.
- [Dolgellau Conservation Area Appraisal](https://eryri.gov.wales/wp-content/uploads/2022/09/9-Dolgellau-CMP.pdf): local dolerite/slate masonry, historic limewash/render, slate roofs.
- [Beddgelert Conservation Area Appraisal](https://eryri.gov.wales/wp-content/uploads/2026/09/Beddgelert-CAA-2026_Redacted.pdf): local stone, render, little brick, slate roofs.
- [Nantmor Conservation Area Appraisal](https://eryri.gov.wales/wp-content/uploads/2026/09/Nantmor-CAA-2026-low-res.pdf): settlement-scale local-stone evidence; no roof cue inferred.
- [Aberdyfi Conservation Area Appraisal](https://eryri.gov.wales/wp-content/uploads/2026/09/Aberdyfi-CAA-Final-2026-low-res.pdf): current painted render, some earlier thin schist and painted brick, slate roofs.
- [Shalden Conservation Area](https://www.easthants.gov.uk/sites/default/files/documents/ShaldenConservationArea.pdf): flint/brick and other documented local materials; plain clay tiles.
- [Peasemore Conservation Area Appraisal](https://www.westberks.gov.uk/media/35094/Peasemore-Conservation-Area-Appraisal/pdf/Peasemore_CAA_-_FINAL_REVISION_including_comments.pdf?m=1738946131660): cob, flint, timber, thatch and later brick/tile history.
- [Somerford Keynes Conservation Area Appraisal](https://www.cotswold.gov.uk/media/ib1hkk5b/somerford-keynes-conservation-area-appraisal.pdf): coursed local stone; stone slate, blue slate and clay tile alternatives.
- [Ebrington Conservation Area Appraisal](https://www.cotswold.gov.uk/media/tf4j2zth/ebrington-conservation-area-appraisal.pdf): local natural stone and a documented mix of stone slate, slate, clay tile and thatch.
- [Chedworth Conservation Area Statement](https://www.cotswold.gov.uk/media/azrjlh1u/chedworth-conservation-area-statement.pdf): limestone, limewash and mostly natural stone-slate roofs.
- [Blockley Conservation Area Statement](https://www.cotswold.gov.uk/media/wfzpbmbw/blockley-conservation-area-statement.pdf): local historic village statement used for a moderate Cotswold stone / mixed roofing cue.
- [Bourton-on-the-Water Conservation Area Statement](https://www.cotswold.gov.uk/media/jg2oidjn/bourton-on-the-water-conservation-area-statement.pdf): Cotswold stone historic centre; no roof code assigned from this source.
- [Clwydian Range and Dee Valley AONB Supplementary Planning Guidance](https://www.denbighshire.gov.uk/en/documents/planning-and-building-regulations/ldp/supplementary-planning-guidance/adopted-spg-documents/clwydian-range-and-dee-valley-area-of-outstanding-natural-beauty.pdf) and [Landscape and Nature Recovery assessment](https://clwydianrangeanddeevalleyaonb.org.uk/wp-content/uploads/2025/07/Accessible-Landscape-Nature-Recovery-ENG.pdf): regional stone/render and Welsh-slate cues, plus identification of Nannerch as a traditional stone village.
- [Llanbedr Dyffryn Clwyd historic landscape record](https://www.heneb.org.uk/archive/cpat/projects/longer/histland/clwyd/1028.htm): local heritage record of stone and brick houses with slate roofs.
- [Llanfair Dyffryn Clwyd historic landscape record](https://heneb.org.uk/hcla/the-vale-of-clwyd/llanfair-dyffryn-clwyd-denbighshirehlca-1025/): local limestone, slate-roof, dry-stone wall and later brick evidence.
- [Bethersden Village Design Statement](https://www.ashford.gov.uk/media/sphpkbsh/bethersden-village-design-statement.pdf): local brick, timber-frame, render/weatherboard/tile-hanging and Kent peg tile/slate roof evidence.
- [Little Chart Forstal Conservation Area Appraisal](https://www.ashford.gov.uk/media/mfxh0jr5/little-chart-forstal.pdf): local ragstone, Kent peg tile, thatch and weatherboarding.
- Existing regional sources referenced by source ID: `llyn` (Llŷn AONB Management Plan), `dorset_stone` (Dorset stone/geology guide), `isle` (Isle of Wight National Landscape), and `north_wessex` (North Wessex Downs landscape assessment). Their original attribution and paraphrase remain in `cues.py`.

All notes are original paraphrases. No source images or long source excerpts are included.

## Verification and limits

The 33 UIDs were looked up in the read-only `cache/towns/towns.sqlite3` feature table. Each name and centre is the exact catalogue record name and rounded BNG easting/northing. Region-sensitive matches were checked against their settlements: the Clwyd records are Denbighshire; Maentwrog, Dolgellau and Nantmor are Eryri; Shalden is East Hampshire; Peasemore is West Berkshire; the Kent entries are Ashford Borough; the Cotswold villages are in Cotswold District; the Purbeck villages are in Dorset; the Isle entries are Isle of Wight; and the remaining BNG points align with Llŷn or the North Wessex Downs corridor.

The module exports the same `SOURCES` and `CUES` record shapes and uses only the existing wall/roof vocabulary. It contains no UID from the current 52-entry catalogue. The conservation-area sources describe historic cores, while the regional sources only support weak landscape priors. `radius_m` is a review hint, not a surveyed boundary, and none of the records assigns a material to individual buildings or estimates prevalence outside the stated source scope.
