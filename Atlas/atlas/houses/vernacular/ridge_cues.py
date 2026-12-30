"""Additional vernacular wall and roof cues for gliding-country settlements.

Records are settlement-core samples; radius_m is a review hint only. Local
appraisal evidence is preferred; explicitly regional rows remain weak priors.
"""

from __future__ import annotations

# The regional rows also use the existing regional sources in cues.py.
SOURCES = {
    "abergwyngregyn_ridge": {
        "org": "Eryri National Park Authority",
        "url": "https://eryri.gov.wales/wp-content/uploads/2022/09/3-Abergwyngregyn-CMP.pdf",
        "scope": "local",
        "note": "The appraisal describes local granite and salvaged fieldstone, other stone and slate types, rendered surfaces, and slate roofing; thatch is historical evidence for agricultural buildings. Brick and slate dressings appear as details, not a dominant wall finish.",
    },
    "nant_peris_ridge": {
        "org": "Eryri National Park Authority",
        "url": "https://eryri.gov.wales/wp-content/uploads/2022/09/13-Nant-Peris-CMP.pdf",
        "scope": "local",
        "note": "The village appraisal identifies fieldstone, granite and gritstone walls, later painted render and slate as the principal roof covering. It discusses the conservation area and its historic building groups directly.",
    },
    "maentwrog_ridge": {
        "org": "Eryri National Park Authority",
        "url": "https://eryri.gov.wales/wp-content/uploads/2022/09/14-Maentwrog-CMP.pdf",
        "scope": "local",
        "note": "The appraisal describes local iron-rich igneous stone and schist, coursed fronts and rubble rear walls, occasional former limewash/render, and slate roofs. These are conservation-area cues, not a claim about every later house.",
    },
    "dolgellau_ridge": {
        "org": "Eryri National Park Authority",
        "url": "https://eryri.gov.wales/wp-content/uploads/2022/09/9-Dolgellau-CMP.pdf",
        "scope": "local",
        "note": "The town appraisal identifies locally quarried dolerite and slate, rough or squared rubble and ashlar, historic limewash/render, and slate roofs. Brick is noted as uncommon; no brick cue is coded.",
    },
    "beddgelert_ridge": {
        "org": "Eryri National Park Authority",
        "url": "https://eryri.gov.wales/wp-content/uploads/2026/09/Beddgelert-CAA-2026_Redacted.pdf",
        "scope": "local",
        "note": "The appraisal describes locally quarried dolerite, rhyolite and granite in rubble and dressed work, some render, little visible brick, and historic rough-cut local slate now largely replaced by machine-cut slate.",
    },
    "nantmor_ridge": {
        "org": "Eryri National Park Authority",
        "url": "https://eryri.gov.wales/wp-content/uploads/2026/09/Nantmor-CAA-2026-low-res.pdf",
        "scope": "local",
        "note": "The appraisal discusses Nantmor’s historic stone buildings and local-stone boundary fabric. The settlement-scale cue is local stone; the document does not support a town-wide roof material estimate, so no roof code is assigned.",
    },
    "aberdyfi_ridge": {
        "org": "Eryri National Park Authority",
        "url": "https://eryri.gov.wales/wp-content/uploads/2026/09/Aberdyfi-CAA-Final-2026-low-res.pdf",
        "scope": "local",
        "note": "Aberdyfi’s conservation-area appraisal says painted render is the most common present wall finish, with earlier thin schist stonework and some painted brick; roofs are slate. The coastal resort core is materially distinct from surrounding rural villages.",
    },
    "clwyd_aonb_ridge": {
        "org": "Denbighshire County Council, Clwydian Range and Dee Valley AONB Supplementary Planning Guidance",
        "url": "https://www.denbighshire.gov.uk/en/documents/planning-and-building-regulations/ldp/supplementary-planning-guidance/adopted-spg-documents/clwydian-range-and-dee-valley-area-of-outstanding-natural-beauty.pdf",
        "related_urls": ["https://clwydianrangeanddeevalleyaonb.org.uk/wp-content/uploads/2025/07/Accessible-Landscape-Nature-Recovery-ENG.pdf"],
        "scope": "regional",
        "note": "The AONB guidance describes stone and white/cream render as predominant in its landscape, Welsh slate roofs, and reddish/brown brick nearer the Vale of Clwyd and Llangollen. These are regional priors, with geographic weighting, not village-level prevalence.",
    },
    "llanbedr_dyffryn_clwyd": {
        "org": "Heneb: Clwyd-Powys Archaeological Trust, Historic Landscape Character Area 1028",
        "url": "https://www.heneb.org.uk/archive/cpat/projects/longer/histland/clwyd/1028.htm",
        "scope": "local-landscape",
        "note": "The heritage record names Llanbedr Dyffryn Clwyd and describes its 18th–20th-century brick and stone houses with slate roofs, alongside an older stone inn and toll house. It is a village-scale historic-landscape description rather than a house count.",
    },
    "llanfair_dyffryn_clwyd": {
        "org": "Heneb, Historic Environment Character Area 1025",
        "url": "https://heneb.org.uk/hcla/the-vale-of-clwyd/llanfair-dyffryn-clwyd-denbighshirehlca-1025/",
        "scope": "local-landscape",
        "note": "The character-area record describes Llanfair Dyffryn Clwyd’s limestone buildings with slate roofs, some dry-stone garden walls, and later brick buildings. It also notes older timber/thatch and rendered stone; the listed codes summarise those documented phases.",
    },
    "bethersden_ridge": {
        "org": "Bethersden Parish Council, Village Design Statement hosted by Ashford Borough Council",
        "url": "https://www.ashford.gov.uk/media/sphpkbsh/bethersden-village-design-statement.pdf",
        "scope": "local-parish",
        "note": "The parish statement describes brick as the most commonly seen wall material, with timber framing, lime plaster/render, infill, weatherboarding and upper tile-hanging also present. Most roofs are Kent peg tile; some slate and machine-made clay tiles occur.",
    },
    "little_chart_forstal_ridge": {
        "org": "Ashford Borough Council, Little Chart Forstal Conservation Area Appraisal",
        "url": "https://www.ashford.gov.uk/media/mfxh0jr5/little-chart-forstal.pdf",
        "scope": "local",
        "note": "The appraisal identifies traditional ragstone and Kent peg tiles as prevalent in the conservation area, with thatch and weatherboarding also present. This is a small historic village-core sample.",
    },
    "shalden_ridge": {
        "org": "East Hampshire District Council",
        "url": "https://www.easthants.gov.uk/sites/default/files/documents/ShaldenConservationArea.pdf",
        "scope": "local",
        "note": "The conservation-area description identifies flint with brick or Bath-stone dressings as predominant, alongside timber frame with brick infill, brick, tile-hanging and plain clay tile roofs in named cottages. The coded palette is limited to the described types.",
    },
    "peasemore_ridge": {
        "org": "West Berkshire Council",
        "url": "https://www.westberks.gov.uk/media/35094/Peasemore-Conservation-Area-Appraisal/pdf/Peasemore_CAA_-_FINAL_REVISION_including_comments.pdf?m=1738946131660",
        "scope": "local",
        "note": "The Peasemore appraisal records flint, cob and timber among earlier West Berkshire materials, thatch on smaller houses, later clay tiles, and a transition toward stone and brick. The cues are for the historic conservation-area fabric, not newer estates.",
    },
    "cotswold_somerford": {
        "org": "Cotswold District Council",
        "url": "https://www.cotswold.gov.uk/media/ib1hkk5b/somerford-keynes-conservation-area-appraisal.pdf",
        "scope": "local",
        "note": "The village appraisal describes coursed local natural stone, with ashlar on higher-status buildings, and natural stone-slate roofs alongside natural blue slate and red clay tile. Stone boundary walls are also specifically described.",
    },
    "cotswold_ebrington": {
        "org": "Cotswold District Council",
        "url": "https://www.cotswold.gov.uk/media/tf4j2zth/ebrington-conservation-area-appraisal.pdf",
        "scope": "local",
        "note": "The appraisal identifies local natural stone, generally coursed rubble, and a mix of stone slate, blue slate, clay tile and thatch (the latter now unusual); stone front and retaining walls are widespread. It describes a diverse historic core.",
    },
    "cotswold_chedworth": {
        "org": "Cotswold District Council",
        "url": "https://www.cotswold.gov.uk/media/azrjlh1u/chedworth-conservation-area-statement.pdf",
        "scope": "local",
        "note": "The statement describes local limestone, usually coarse rubble with dressed details, a strong historic limewash tradition, and roofs mostly in natural stone slate. A few later outbuildings use clay pantiles or Welsh slate; thatch is exceptional.",
    },
    "cotswold_blockley": {
        "org": "Cotswold District Council and Blockley Parish Council",
        "url": "https://www.cotswold.gov.uk/media/wfzpbmbw/blockley-conservation-area-statement.pdf",
        "scope": "local",
        "note": "The adopted village statement discusses local historic materials and the particular mix of materials across Blockley’s cottage, mill and workers’ terrace groups. This entry uses the documented Cotswold stone and slate baseline; it does not imply uniformity across the full settlement.",
    },
    "cotswold_bourton_water": {
        "org": "Cotswold District Council",
        "url": "https://www.cotswold.gov.uk/media/jg2oidjn/bourton-on-the-water-conservation-area-statement.pdf",
        "scope": "local",
        "note": "The conservation-area statement describes the older village centre as a group of Cotswold stone buildings. The material cue is confined to that historic core; the source is not a survey of later development or roof prevalence.",
    },
}

# uid, exact catalogue name, rounded BNG easting/northing, radius, source,
# walls, roofs, strength
_ROWS = [
    ("n673763417", "Abergwyngregyn", 265625, 372696, 550, "abergwyngregyn_ridge", ("local_stone", "render", "brick"), ("natural_slate", "thatch"), "strong"),
    ("n29581131", "Nant Peris", 260792, 358396, 500, "nant_peris_ridge", ("local_stone", "render"), ("natural_slate",), "strong"),
    ("n29217420", "Maentwrog", 266564, 340558, 550, "maentwrog_ridge", ("local_stone", "limewash"), ("natural_slate",), "strong"),
    ("n26108893", "Dolgellau", 272807, 317786, 750, "dolgellau_ridge", ("local_stone", "limewash", "render"), ("natural_slate",), "strong"),
    ("n25580892", "Beddgelert", 259026, 348106, 550, "beddgelert_ridge", ("local_stone", "render"), ("natural_slate",), "strong"),
    ("n29216646", "Nantmor", 259897, 346059, 450, "nantmor_ridge", ("local_stone",), (), "moderate"),
    ("n30794993", "Aberdyfi", 260855, 296123, 700, "aberdyfi_ridge", ("render", "local_stone", "brick"), ("natural_slate",), "strong"),
    ("n286510552", "Llanbedr Dyffryn Clwyd", 314670, 359383, 550, "llanbedr_dyffryn_clwyd", ("brick", "local_stone"), ("natural_slate",), "moderate"),
    ("n1123200791", "Llanfair Dyffryn Clwyd", 313297, 355535, 600, "llanfair_dyffryn_clwyd", ("limestone", "brick", "timber_frame", "render"), ("natural_slate", "thatch"), "moderate"),
    ("n443920733", "Nannerch", 316603, 369528, 500, "clwyd_aonb_ridge", ("local_stone", "render"), ("natural_slate",), "regional"),
    ("n287054574", "Llanferres", 318831, 360575, 500, "clwyd_aonb_ridge", ("local_stone", "render"), ("natural_slate",), "regional"),
    ("n5337994501", "Bodfari", 309228, 370097, 500, "clwyd_aonb_ridge", ("local_stone", "render", "brick"), ("natural_slate",), "regional"),
    ("n306437902", "Bethersden", 592720, 140044, 600, "bethersden_ridge", ("brick", "timber_frame", "render", "weatherboard", "tile_hanging", "local_stone"), ("kent_peg_tile", "natural_slate", "plain_clay_tile"), "strong"),
    ("n3332085214", "Little Chart Forstal", 595207, 145863, 450, "little_chart_forstal_ridge", ("local_stone", "weatherboard"), ("kent_peg_tile", "thatch"), "strong"),
    ("n498716220", "Shalden", 469688, 141935, 500, "shalden_ridge", ("flint", "brick", "timber_frame", "tile_hanging"), ("plain_clay_tile",), "strong"),
    ("n339505340", "Peasemore", 445747, 177342, 550, "peasemore_ridge", ("cob", "flint", "timber_frame", "brick", "local_stone"), ("thatch", "plain_clay_tile"), "moderate"),
    ("n328154180", "Somerford Keynes", 402019, 195068, 550, "cotswold_somerford", ("limestone",), ("stone_slate", "natural_slate", "plain_clay_tile"), "strong"),
    ("n279294763", "Ebrington", 418532, 239984, 550, "cotswold_ebrington", ("cotswold_limestone",), ("stone_slate", "natural_slate", "plain_clay_tile", "thatch"), "strong"),
    ("n255446712", "Chedworth", 405215, 211992, 550, "cotswold_chedworth", ("limestone", "limewash"), ("stone_slate", "pantile", "natural_slate", "thatch"), "strong"),
    ("n278978890", "Blockley", 416409, 235027, 600, "cotswold_blockley", ("cotswold_limestone", "brick"), ("stone_slate", "plain_clay_tile", "natural_slate"), "moderate"),
    ("n17857184", "Bourton-on-the-Water", 416801, 220640, 650, "cotswold_bourton_water", ("cotswold_limestone",), (), "moderate"),
    ("n29208014", "Abersoch", 231136, 327964, 600, "llyn", ("local_stone", "render"), ("natural_slate",), "regional"),
    ("n21620264", "Llanbedrog", 232660, 331922, 550, "llyn", ("local_stone", "render"), ("natural_slate",), "regional"),
    ("n1505432771", "Pwllheli", 237362, 335013, 700, "llyn", ("local_stone", "render"), ("natural_slate",), "regional"),
    ("n29219529", "Swanage", 403125, 78777, 700, "dorset_stone", ("purbeck_stone", "local_stone"), (), "regional-geology"),
    ("n26044908", "Worth Matravers", 397365, 77433, 500, "dorset_stone", ("purbeck_stone", "local_stone"), (), "regional-geology"),
    ("n29820186", "Langton Matravers", 399647, 78676, 550, "dorset_stone", ("purbeck_stone", "local_stone"), (), "regional-geology"),
    ("n11398996", "Ventnor", 456510, 77553, 650, "isle", ("local_stone", "limestone", "brick"), ("natural_slate", "thatch"), "regional"),
    ("n8092847", "Freshwater", 433787, 86973, 650, "isle", ("local_stone", "limestone", "brick"), ("natural_slate", "thatch"), "regional"),
    ("n12018726", "Chale", 448509, 77746, 500, "isle", ("local_stone", "limestone", "brick"), ("natural_slate", "thatch"), "regional"),
    ("n21517801", "Kintbury", 438303, 166841, 550, "north_wessex", ("brick", "flint"), ("plain_clay_tile",), "moderate"),
    ("n21517367", "Pewsey", 416478, 160054, 650, "north_wessex", ("brick", "local_stone"), (), "regional"),
    ("n3005363828", "Axford", 423782, 170096, 450, "north_wessex", ("brick", "flint"), ("plain_clay_tile",), "moderate"),
]

CUES = tuple({
    "uid": uid,
    "place": place,
    "easting": easting,
    "northing": northing,
    "radius_m": radius,
    "source_id": source_id,
    "walls": list(walls),
    "roofs": list(roofs),
    "strength": strength,
} for uid, place, easting, northing, radius, source_id, walls, roofs, strength in _ROWS)
