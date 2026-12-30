"""Curated vernacular wall and roof cues, with evidence links.

Each point is a sample of a named settlement core. A radius is a review/search
hint only; it is not a claim that all buildings in that circle share a fabric.
Broader landscape guidance is marked ``regional`` and should be treated as a
prior, while settlement appraisals are marked ``local``.
"""

from __future__ import annotations

import sqlite3
from . import ridge_cues

WALL_CODES = frozenset({
    "brick", "flint", "chalk_clunch", "limestone", "cotswold_limestone",
    "sandstone", "purbeck_stone", "local_stone", "timber_frame",
    "weatherboard", "render", "limewash", "tile_hanging", "cob",
})
ROOF_CODES = frozenset({
    "plain_clay_tile", "kent_peg_tile", "pantile", "natural_slate",
    "stone_slate", "thatch", "mixed_roofing",
})

# Source notes are original paraphrases. ``scope`` is deliberately explicit:
# local = the source discusses this settlement; regional = broader guidance.
SOURCES = {
    "lasham": {
        "org": "East Hampshire District Council, Landscape Character Assessment",
        "url": "https://www.easthants.gov.uk/sites/default/files/2024-07/Landscape%20character%20type%202%20-%20Downland%20Mosaic.pdf",
        "scope": "local-landscape",
        "note": "The council groups Lasham and Shalden as small informal lane villages and identifies red brick, flint and white render with clay tiles and thatch as the dominant local building palette. The source is a landscape character description, not a house-by-house survey.",
    },
    "bentworth": {
        "org": "East Hampshire District Council",
        "url": "https://www.easthants.gov.uk/sites/default/files/documents/BentworthConservationArea.pdf",
        "scope": "local",
        "note": "The appraisal describes red brick with blue headers, flint with brick dressings and smooth stucco, often over earlier timber frames. Handmade clay tile is the principal roof, with some long-straw thatch and slate on 18th-century stuccoed houses; roofs vary in pitch.",
    },
    "east_hants": {
        "org": "East Hampshire District Council",
        "url": "https://www.easthants.gov.uk/sites/default/files/documents/EB-BEH-11.pdf",
        "scope": "regional",
        "note": "The settlement character study describes older village buildings in flint with brick quoins, later red brick and colour-washed render; plain clay tile and slate predominate, with long-straw thatch less frequent. It explicitly includes Medstead and Chawton among settlements in the study area.",
    },
    "cheriton": {
        "org": "Winchester City Council",
        "url": "https://www.winchester.gov.uk/assets/attach/21687/Cheriton-Conservation-Area-Technical-Assessment-Feb-1998.pdf",
        "scope": "local",
        "note": "Cheriton is described as materially varied: timber frame, brick or colour-washed brick, rendered brick, flint with brick lacing and weatherboarding occur among thatched buildings; some have clay-tile extensions or re-roofing. Brick-and-flint is a recurring combination.",
    },
    "alresford": {
        "org": "Winchester City Council",
        "url": "https://www.winchester.gov.uk/assets/attach/31542/New-Alresford-Conservation-AreaTechnical-Assessment-Pt3.pdf",
        "scope": "local",
        "note": "The town assessment reports a diverse mix: older flint cottages (some painted), brick, tile-hanging and render; slate is the main roof in one described character area, alongside tile and later interlocking concrete coverings.",
    },
    "winchester_lca": {
        "org": "Winchester City Council",
        "url": "https://www.localplan.winchester.gov.uk/LibraryAssets/inline/32/WCC-Landscape-Character-Assessment-2022-Main-Document-1-.pdf",
        "scope": "regional",
        "note": "The landscape assessment identifies a broad Hampshire valley-settlement palette of flint, brick, clay plain tile, and long-straw or combed-wheat-reed thatch; it is a regional cue rather than a settlement-specific count.",
    },
    "andover": {
        "org": "Test Valley Borough Council",
        "url": "https://www.testvalley.gov.uk/assets/attach/16058/AndoverCAAMP_20July2021.pdf",
        "scope": "local",
        "note": "The appraisal says red brick is the predominant cladding in Andover; yellow/buff brick and timber-framed buildings with render infill also occur. Older traditional roofs include handmade clay tiles, with Welsh slate also present; flint is uncommon in domestic walls.",
    },
    "east_meon": {
        "org": "South Downs National Park Authority",
        "url": "https://www.southdowns.gov.uk/wp-content/uploads/2015/07/East-Meon-CAAMP-2015.pdf",
        "scope": "local",
        "note": "The local appraisal and pattern book describe timber frame, brick, painted render and flint (especially walls, more sparingly on buildings); Meon Valley roofs are usually plain clay tile or thatch, with older images indicating thatch was formerly more common.",
    },
    "exton": {
        "org": "South Downs National Park Authority",
        "url": "https://www.southdowns.gov.uk/wp-content/uploads/2019/12/Exton-CAAMP.pdf",
        "scope": "local",
        "note": "The appraisal identifies substantial timber-frame and brick construction, few whole-flint façades, and historical evidence that thatch was once the leading roof covering.",
    },
    "alfriston": {
        "org": "South Downs National Park Authority",
        "url": "https://www.southdowns.gov.uk/wp-content/uploads/2015/04/Alfriston-Conservation-Area-Appraisal-Management-Plan.pdf",
        "scope": "local",
        "note": "Flint is locally abundant and prominent in boundary walls, with some building use; brick, timber framing, render and tile-hanging also appear. Clay plain tiles cover most roofs today; Horsham stone slate and Welsh slate are examples rather than the dominant roof form.",
    },
    "south_downs": {
        "org": "Natural England, National Character Area Profile",
        "url": "https://nationalcharacterareas.co.uk/south-downs/analysis-landscape-attributes-opportunities/",
        "scope": "regional",
        "note": "The NCA profile characterises downland villages with a vernacular of flint and brick and roofs of tile or slate. Use only as a broad regional prior.",
    },
    "bibury": {
        "org": "Cotswold District Council",
        "url": "https://cotswold.gov.uk/media/zqzlmk15/bibury-conservation-area-statement.pdf",
        "scope": "local",
        "note": "The statement describes most walls as local Cotswold rubble, coursed or random; ashlar is for higher-status buildings. Cream quarry stone weathers grey, and limewash survives under eaves and on sheltered walls. Roughcast is uncommon, brick very rare; original Cotswold stone slate roofs largely survive.",
    },
    "cotswold_general": {
        "org": "Wychavon District Council, Broadway Conservation Area Appraisal",
        "url": "https://www.wychavon.gov.uk/component/fileman/file/Documents/Planning/Conservation%20Area%20Appraisals/Broadway%20Conservation%20Area%20Appraisal%20pt%202.pdf?container=fileman-files&routed=1",
        "scope": "regional",
        "note": "The appraisal describes Cotswold limestone as the prevalent material for buildings and roofs, while timber-framed buildings and some Welsh slate or red plain clay tiles occur. The latter roof materials are alternatives, not the dominant local historic palette.",
    },
    "campden": {
        "org": "Chipping Campden Neighbourhood Plan, AECOM design guide",
        "url": "https://www.cotswold.gov.uk/media/e1ydalnx/annex-e-270924-final-campden-design-guide.pdf",
        "scope": "local-sample",
        "note": "The settlement guide reports a sampled historic core overwhelmingly built in local stone: coursed rubble and ashlar dominate, with visible timber frame and brick uncommon. Its roof sample ranks stone slate ahead of slate; clay tile and thatch are uncommon. The source is a local building sample, not an aerial-wide estimate.",
    },
    "burford": {
        "org": "West Oxfordshire District Council planning record, heritage appraisal by Walsingham Planning",
        "url": "https://docs.planning.org.uk/20241018/139/SKGX9GRKKJK00/p33kufr2ljp33nfl.pdf",
        "scope": "local-row",
        "note": "A 2024 heritage assessment of a High Street listed building records honey-coloured Cotswold stone walls and a steep dark slate-tiled roof, and notes cohesion with its adjoining historic group. This is a defensible row-scale cue, not a town-wide prevalence estimate.",
    },
    "painswick": {
        "org": "Stroud District Council planning record, heritage appraisal by HCUK Group",
        "url": "https://docs.planning.org.uk/20210720/130/QUOQIBPNMOC00/u7zkutaaeiqvjn2p.pdf",
        "scope": "local-historic-core",
        "note": "The appraisal describes the conservation area as a materially coherent historic Cotswold settlement and cites the local silver-grey Painswick stone tradition. A stone-slate roof is documented for one ancillary proposal only, so this entry records walling evidence and makes no general roof claim.",
    },
    "wye": {
        "org": "Ashford Borough Council",
        "url": "https://www.ashford.gov.uk/media/5oxptb5o/cd-18c-design-and-access-part-1.pdf",
        "scope": "local",
        "note": "Wye’s historic core has a deliberately mixed palette: red stock brick with Kent peg tile, painted render/stucco with peg tile or slate, yellow stock brick, weatherboarding, upper-level clay tile-hanging, and ragstone/flint/brick boundary fabric.",
    },
    "kent_peg": {
        "org": "Swale Borough Council",
        "url": "https://services.swale.gov.uk/meetings/documents/s29256/Appendix%20II_Cellar%20Hill%20and%20Greenstreet%20CACA%20_PC%20doc.pdf",
        "scope": "regional",
        "note": "A north Kent appraisal explains the recurring historic combination of timber frame, brick, occasional render/flint, and thatch then Kent peg tiles; slate became more common after rail access. This is regional context and not a specific description of Challock.",
    },
    "lambourn": {
        "org": "Lambourn Parish Council",
        "url": "https://lambourn-pc.gov.uk/wp-content/uploads/2024/09/Appendix_A_Lambourn-Character-Appraisal-Sept-24-rev-A.pdf",
        "scope": "local-parish",
        "note": "The parish appraisal details flint alone or paired with brick/stone, chalk cob, and timber frame. Historically long-straw thatch was prominent, later often replaced with red plain clay tiles; Welsh blue-grey slate appears from the 19th century. It warns that modern concrete tiles are visually discordant.",
    },
    "north_wessex": {
        "org": "North Wessex Downs AONB, Integrated Landscape Character Assessment",
        "url": "https://www.westberks.gov.uk/media/36254/N-Wessex-Downs-Area-of-Outstanding-Natural-Beauty-Integrated-Landscape-Character-Assessment/pdf/N_Wessex_Downs_Area_of_Outstanding_Natural_Beauty_Integrated_Landscape_Character_Assessment.pdf",
        "scope": "regional",
        "note": "For the Kennet valley settlements the assessment distinguishes brick/flint and clay tile east of Marlborough from sarsen stone and brick west of it. This supports a spatial transition, not a uniform county-wide cue.",
    },
    "goring": {
        "org": "South Oxfordshire District Council",
        "url": "https://www.southandvale.gov.uk/app/uploads/sites/2/2026/01/Goring-WIP-adopted.pdf",
        "scope": "local",
        "note": "Goring’s appraisal says flint is abundant and widely used in buildings and walls; hard chalk/clunch survives only rarely. Brick and tile were local historic supplies; later Victorian buildings brought varied brickwork and slate by rail.",
    },
    "streatley": {
        "org": "West Berkshire Council",
        "url": "https://www.westberks.gov.uk/media/35092/Streatley-Conservation-Area-Appraisal/pdf/STREATLEYCAA_FINAL_-_Aug_2010.pdf",
        "scope": "local",
        "note": "The appraisal identifies brick and flint as the local wall palette and plain clay tiles as an extensive roof covering; the elevated setting makes the tiled roofscape especially visible.",
    },
    "chilterns": {
        "org": "Chilterns National Landscape",
        "url": "https://www.chilterns.org.uk/wp-content/uploads/2021/06/2019-2024_Chilterns_Management_Plan_DEVELOPMENT_compressed.pdf",
        "scope": "regional",
        "note": "The management plan describes local brick, flint and clay roof tiles as characteristic, with clunch and local timber also available. Its classic example is a cottage-scale combination of brick/flint walls and clay-tile roofs.",
    },
    "isle": {
        "org": "Isle of Wight National Landscape",
        "url": "https://isleofwight-nl.org.uk/visit/historic-environment/",
        "scope": "regional",
        "note": "The landscape authority describes island vernacular as geologically varied: greensand, Bembridge limestone, chalk or local brick walls, with slate or thatch roofs. It is a broad island-level palette.",
    },
    "godshill": {
        "org": "Isle of Wight Council, Godshill Parish Supplementary Planning Document",
        "url": "https://www.iow.gov.uk/media/348/2779-Executive-Report-306515-Appendix-1-Proposed-Godshill-parish-SPD-v1/pdf/2779-Executive-Report-306515-Appendix-1-Proposed-Godshill-parish-SPD-v1.pdf",
        "scope": "local",
        "note": "The parish character material singles out extensive island stone and thatch in Godshill; treat this as a salient historic core cue, not a claim that all roofs are thatched.",
    },
    "dorset_stone": {
        "org": "Dorset Dry Stone Walling Association",
        "url": "https://dorsetdswa.org.uk/about-dry-stone-walls/geology/",
        "scope": "regional-localised-geology",
        "note": "The county stone guide maps strongly localised building stones: Blue Lias around Lyme Regis, Inferior Oolite around Burton Bradstock, and Purbeck/Portland stone in the peninsula. It describes geology and stone use, not domestic prevalence.",
    },
    "burton": {
        "org": "Burton Bradstock Heritage Group",
        "url": "https://burtonbradstock.org.uk/Heritage%20coast/Geology%20and%20Building%20Stone/Geology%20and%20building%20stone%20article.htm",
        "scope": "local",
        "note": "The village heritage account identifies local quarry beds as sources of building stone in Burton Bradstock; the evidence is for local stone availability and surviving fabric, not a quantified share of houses.",
    },
    "iow_bgs": {
        "org": "British Geological Survey",
        "url": "https://webapps.bgs.ac.uk/memoirs/docs/B07302.html",
        "scope": "regional-localised-geology",
        "note": "The geological memoir records local rubblestone used in villages including Brook, Mottistone, Brighstone and Yafford. It supports localized stone construction, but not a uniform island wall finish.",
    },
    "talgarth": {
        "org": "Bannau Brycheiniog National Park Authority",
        "url": "https://bannau.cymru/wp-content/uploads/Talgarth-Conservation-Area-Appraisal.pdf",
        "scope": "local",
        "note": "The Talgarth appraisal’s illustrated local examples identify sandstone rubble laid roughly to courses, dressed stone quoins, Welsh slate roofs, and also slate with smooth render. It recommends matching slate color/size/texture and notes sandstone tiles in specialised historic repair.",
    },
    "hay": {
        "org": "Bannau Brycheiniog National Park Authority",
        "url": "https://www.beacons-npa.gov.uk/wp-content/uploads/Enc.-2-for-Brecon-Hay-on-Wye-and-Talgarth-Conservation-Area-Appraisals-review.pdf",
        "scope": "local",
        "note": "The reviewed Hay-on-Wye appraisal says natural Welsh slate is the predominant traditional roof covering, with some older stone tiles. The excerpt is roofing evidence; no wall code inferred here.",
    },
    "crickhowell": {
        "org": "Bannau Brycheiniog National Park Authority",
        "url": "https://www.beacons-npa.gov.uk/wp-content/uploads/Crickhowell_Character_Appraisal_Final_Eng.docx1.pdf",
        "scope": "local",
        "note": "The appraisal identifies local red sandstone as the principal historic walling, with some painted/limewashed stone and widespread painted render. Natural Welsh slate is the predominant roof; a few red clay tile examples are recorded.",
    },
    "llyn": {
        "org": "Gwynedd Council, Llŷn AONB Management Plan",
        "url": "https://democracy.gwynedd.llyw.cymru/documents/s6212/Appendix%201%20-%20Landscape%20and%20Coast.pdf",
        "scope": "regional",
        "note": "The plan describes stone, pebbledash and other render finishes as common across Llŷn and says slate roofs are a defining traditional choice. It is regional rather than Nefyn-specific evidence.",
    },
    "aboyne": {
        "org": "Aberdeenshire Council; Historic Environment Scotland",
        "url": "https://abshirepublications.blob.core.windows.net/acblobstorage/02c230e6-83b6-40fc-8dc2-9b61769fae02/castlepark.pdf",
        "related_urls": ["https://portal.historicenvironment.scot/designation/LB47050"],
        "scope": "local",
        "note": "Aboyne’s masterplan identifies granite, timber and plain dry-dash render in housing designed with local character in mind. A nearby historic cottage listing records coursed granite rubble with a grey slate roof. This supports a mixed local palette, not a single dominant finish.",
    },
    "kinnesswood": {
        "org": "Portmoak Community Council, Kinnesswood Conservation Area Appraisal",
        "url": "https://www.portmoak.org/pdf/conservation/Kinnesswood_CAA.pdf",
        "scope": "local",
        "note": "The appraisal describes squared and random rubble, ashlar and render/dry-dash, with slate prominent along Main Street; it also records pantile roofs on some cottages. The village therefore has a stone-and-slate baseline with visible variation.",
    },
    "north_york": {
        "org": "North York Moors National Park Authority",
        "url": "https://www.northyorkmoors.org.uk/planning/landscape-character-assessment/North-York-Moors-LCA-Update-FINAL-REPORT-December-2021-for-website.pdf",
        "scope": "regional",
        "note": "The landscape assessment describes villages built in local sandstone or limestone, commonly under red pantile roofs; thatch is historically earlier. This is a park-wide pattern with geographic variation.",
    },
    "north_york_design": {
        "org": "North York Moors National Park Authority",
        "url": "https://www.northyorkmoors.org.uk/planning/policy/supplementary-planning-documents/dgpt2.pdf",
        "scope": "regional",
        "note": "The design guide distinguishes rubble limestone and dressed sandstone walls, red clay pantiles, and later black/blue slate; occasional brick is noted, especially near railway-era development.",
    },
    "dunstable": {
        "org": "Central Bedfordshire Council",
        "url": "https://www.centralbedfordshire.gov.uk/migrated_images/dunstable-conservation-2010_tcm3-12953.pdf",
        "scope": "local",
        "note": "Dunstable’s appraisal stresses high-quality local brick building and varied historic rooflines. A separate county chalk-arc study notes Totternhoe stone in churches, not as a general domestic wall cue.",
    },
    "peak_district": {
        "org": "Peak District National Park Authority",
        "url": "https://www.peakdistrict.gov.uk/__data/assets/pdf_file/0021/66810/designguide.pdf",
        "scope": "regional",
        "note": "The design guide describes local gritstone and limestone walling and a regional roof mix including gritstone/stone slate, clay tile and imported slate. It supports Hathersage as a broad Peak District prior, not a point-level building count.",
    },
}

# uid, display name, E, N, radius, source id, wall codes, roof codes, strength
_ROWS = [
    ("n17068792", "Lasham", 467500, 142438, 500, "lasham", ("brick", "flint", "render"), ("plain_clay_tile", "thatch"), "strong"),
    ("n312664111", "Bentworth", 466557, 140158, 650, "bentworth", ("brick", "flint", "render", "timber_frame"), ("plain_clay_tile", "thatch", "natural_slate"), "strong"),
    ("n274409833", "Medstead", 465562, 137160, 700, "east_hants", ("flint", "brick", "render", "timber_frame"), ("plain_clay_tile", "natural_slate", "thatch"), "moderate"),
    ("n29356768", "Chawton", 470869, 137674, 650, "east_hants", ("flint", "brick", "render", "timber_frame"), ("plain_clay_tile", "natural_slate", "thatch"), "moderate"),
    ("n271166", "Cheriton", 458288, 128487, 700, "cheriton", ("brick", "flint", "render", "timber_frame", "weatherboard"), ("thatch", "plain_clay_tile"), "strong"),
    ("n1688829001", "New Alresford", 458824, 132701, 800, "alresford", ("brick", "flint", "render", "tile_hanging"), ("natural_slate", "plain_clay_tile", "mixed_roofing"), "strong"),
    ("n26013883", "Andover", 436467, 145531, 900, "andover", ("brick", "render", "timber_frame"), ("plain_clay_tile", "natural_slate"), "strong"),
    ("n25432220", "East Meon", 467994, 122072, 650, "east_meon", ("brick", "flint", "render", "timber_frame"), ("plain_clay_tile", "thatch"), "strong"),
    ("n2530684292", "West Meon", 464134, 124024, 650, "winchester_lca", ("flint", "brick", "timber_frame", "render"), ("plain_clay_tile", "thatch", "natural_slate"), "moderate"),
    ("n2528382941", "Exton", 461210, 120943, 600, "exton", ("brick", "timber_frame", "flint"), ("thatch", "plain_clay_tile"), "strong"),
    ("n271354", "Marlborough", 418749, 169056, 850, "north_wessex", ("brick", "flint", "local_stone"), ("plain_clay_tile",), "moderate"),
    ("n23212681", "Avebury", 410023, 169902, 700, "north_wessex", ("local_stone", "brick"), ("plain_clay_tile",), "moderate"),
    ("n27460713", "Lambourn", 432653, 178924, 700, "lambourn", ("flint", "brick", "chalk_clunch", "timber_frame"), ("thatch", "plain_clay_tile", "natural_slate"), "strong"),
    ("n27460711", "East Garston", 436515, 176862, 550, "lambourn", ("flint", "brick", "chalk_clunch", "timber_frame"), ("thatch", "plain_clay_tile", "natural_slate"), "moderate"),
    ("n5961393587", "Ramsbury", 427502, 171611, 650, "north_wessex", ("brick", "flint", "local_stone"), ("plain_clay_tile",), "moderate"),
    ("n3410100159", "Mildenhall (Wiltshire)", 421057, 169712, 550, "north_wessex", ("brick", "flint", "local_stone"), ("plain_clay_tile",), "moderate"),
    ("n29839035", "Goring-on-Thames", 460380, 180644, 650, "goring", ("flint", "brick", "chalk_clunch"), ("plain_clay_tile", "natural_slate"), "strong"),
    ("n340213790", "Streatley", 459051, 180677, 600, "streatley", ("brick", "flint"), ("plain_clay_tile",), "strong"),
    ("n259611776", "Aldbury", 496525, 212432, 550, "chilterns", ("brick", "flint", "timber_frame"), ("plain_clay_tile", "thatch"), "regional"),
    ("n257632639", "Hambleden", 478473, 186502, 500, "chilterns", ("brick", "flint", "timber_frame"), ("plain_clay_tile", "thatch"), "regional"),
    ("n22945222", "Watlington", 468989, 194509, 650, "chilterns", ("brick", "flint", "timber_frame"), ("plain_clay_tile", "thatch"), "regional"),
    ("n253859751", "Bibury", 411685, 206646, 700, "bibury", ("cotswold_limestone", "limewash"), ("stone_slate",), "strong"),
    ("n14336562", "Burford", 425205, 212235, 650, "burford", ("cotswold_limestone",), ("natural_slate",), "moderate"),
    ("n25510176", "Broadway", 409672, 237525, 700, "cotswold_general", ("cotswold_limestone", "timber_frame"), ("stone_slate", "natural_slate", "plain_clay_tile"), "moderate"),
    ("n25510167", "Chipping Campden", 415088, 239053, 700, "campden", ("cotswold_limestone", "timber_frame", "brick"), ("stone_slate", "natural_slate", "plain_clay_tile", "thatch"), "strong"),
    ("n26954149", "Painswick", 386665, 209693, 650, "painswick", ("cotswold_limestone",), (), "moderate"),
    ("n26728386", "Wye", 605353, 146768, 700, "wye", ("brick", "flint", "local_stone", "render", "weatherboard", "tile_hanging"), ("kent_peg_tile", "natural_slate"), "strong"),
    ("n29164070", "Chilham", 606918, 153613, 650, "kent_peg", ("brick", "timber_frame", "render", "flint"), ("kent_peg_tile", "thatch", "natural_slate"), "regional"),
    ("n26751344", "Challock", 600977, 150697, 650, "kent_peg", ("brick", "timber_frame", "render", "flint"), ("kent_peg_tile", "thatch", "natural_slate"), "regional"),
    ("n1661606991", "Alfriston", 552003, 103202, 700, "alfriston", ("flint", "brick", "timber_frame", "render", "tile_hanging"), ("plain_clay_tile", "natural_slate"), "strong"),
    ("n370313138", "Firle", 546954, 107325, 550, "south_downs", ("flint", "brick"), ("plain_clay_tile", "natural_slate"), "regional"),
    ("n29543433", "Ditchling", 532637, 115219, 650, "south_downs", ("flint", "brick"), ("plain_clay_tile", "natural_slate"), "regional"),
    ("n87354470", "Glynde", 545695, 108910, 550, "south_downs", ("flint", "brick"), ("plain_clay_tile", "natural_slate"), "regional"),
    ("n9238513", "Godshill (Isle of Wight)", 452848, 81862, 600, "godshill", ("local_stone",), ("thatch",), "strong"),
    ("n9213610", "Niton", 450906, 76642, 600, "isle", ("local_stone", "brick", "render"), ("natural_slate", "thatch"), "regional"),
    ("n4370301", "Shanklin", 458243, 81335, 750, "isle", ("local_stone", "brick", "render"), ("natural_slate", "thatch"), "regional"),
    ("n759988", "Brading", 460698, 87190, 650, "isle", ("local_stone", "brick", "render"), ("natural_slate", "thatch"), "regional"),
    ("n5509843", "Brighstone", 442560, 83021, 500, "iow_bgs", ("local_stone",), (), "moderate"),
    ("n1599375798", "Burton Bradstock", 348739, 89614, 650, "burton", ("local_stone", "limestone"), (), "moderate"),
    ("n1600658119", "Charmouth", 336475, 93569, 600, "dorset_stone", ("local_stone", "limestone"), (), "regional-geology"),
    ("n1215468739", "Lyme Regis", 334131, 92158, 750, "dorset_stone", ("local_stone", "limestone"), (), "regional-geology"),
    ("n1601778805", "Corfe Castle", 396050, 82135, 650, "dorset_stone", ("local_stone", "limestone"), (), "regional-geology"),
    ("n29232080", "Talgarth", 315488, 233824, 650, "talgarth", ("sandstone", "render"), ("natural_slate", "stone_slate"), "strong"),
    ("n29207883", "Nefyn", 230793, 340552, 700, "llyn", ("local_stone", "render"), ("natural_slate",), "regional"),
    ("n29271063", "Hay on Wye", 323039, 242385, 650, "hay", (), ("natural_slate", "stone_slate"), "strong"),
    ("n30808290", "Crickhowell", 321702, 218449, 750, "crickhowell", ("local_stone", "sandstone"), ("natural_slate", "plain_clay_tile"), "moderate"),
    ("n2121641372", "Aboyne", 352864, 798666, 700, "aboyne", ("local_stone", "render", "timber_frame"), ("natural_slate",), "moderate"),
    ("n29346716", "Kinnesswood", 317575, 702972, 500, "kinnesswood", ("local_stone", "render"), ("natural_slate", "pantile"), "strong"),
    ("n4597195926", "Kilburn", 451367, 479554, 550, "north_york", ("sandstone", "limestone"), ("pantile", "natural_slate"), "regional"),
    ("n47875094", "Hathersage", 423104, 381486, 650, "peak_district", ("sandstone", "limestone"), ("stone_slate", "plain_clay_tile", "natural_slate"), "regional"),
    ("n194490879", "Rievaulx", 457640, 485136, 500, "north_york_design", ("sandstone", "limestone"), ("pantile", "natural_slate"), "regional"),
    ("n26744103", "Dunstable", 501893, 221875, 800, "dunstable", ("brick",), ("plain_clay_tile", "natural_slate"), "strong"),
]

CUES = tuple({
    "uid": uid, "place": place, "easting": e, "northing": n,
    "radius_m": radius, "source_id": source,
    "walls": list(walls), "roofs": list(roofs), "strength": strength,
} for uid, place, e, n, radius, source, walls, roofs, strength in _ROWS)


assert not SOURCES.keys() & ridge_cues.SOURCES.keys()
SOURCES.update(ridge_cues.SOURCES)
CUES += ridge_cues.CUES

def validate(towns_db: str | None = None) -> list[str]:
    """Return integrity issues, optionally checking IDs/centres against towns.sqlite3."""
    errors: list[str] = []
    seen: set[str] = set()
    for row in CUES:
        uid = row["uid"]
        if uid in seen:
            errors.append(f"duplicate uid: {uid}")
        seen.add(uid)
        if row["source_id"] not in SOURCES:
            errors.append(f"{uid}: missing source {row['source_id']}")
        if not (100_000 <= row["easting"] <= 800_000 and 0 <= row["northing"] <= 1_300_000):
            errors.append(f"{uid}: implausible BNG point")
        if not (200 <= row["radius_m"] <= 2_000):
            errors.append(f"{uid}: radius outside 200–2000 m")
        for code in row["walls"]:
            if code not in WALL_CODES:
                errors.append(f"{uid}: unknown wall code {code}")
        for code in row["roofs"]:
            if code not in ROOF_CODES:
                errors.append(f"{uid}: unknown roof code {code}")
    for sid, source in SOURCES.items():
        for field in ("org", "url", "scope", "note"):
            if not source.get(field):
                errors.append(f"source {sid}: missing {field}")
    if towns_db is not None:
        with sqlite3.connect(f"file:{towns_db}?mode=ro", uri=True) as db:
            for row in CUES:
                match = db.execute(
                    "select round(easting), round(northing), name from feature where uid = ?",
                    (row["uid"],),
                ).fetchone()
                if match is None:
                    errors.append(f"{row['uid']}: absent from town catalogue")
                elif match[2] != row["place"].split(" (")[0]:
                    errors.append(f"{row['uid']}: settlement name differs from town catalogue")
                elif match[:2] != (row["easting"], row["northing"]):
                    errors.append(f"{row['uid']}: BNG centre differs from town catalogue")
    return errors
