"""Hand-curated runway widths supported by primary operator publications.

Keys are OSM runway way UIDs from the local gliding-field catalogue. Widths
are metres. Do not infer other widths from these entries or from runway
lengths.
"""

WIDTHS = {
    "w69725510": {
        "width_m": 5.5,
        "source_url": "https://www.deesideglidingclub.co.uk/assets/pdf/Site-briefing-for-visiting-light-aircraft-pilots-to-Aboyne-Airfield-May-2024.pdf#page=1",
        "evidence": "Club briefing labels runway 09/27N tarred 520 x 5.5 m.",
    },
    "w69725511": {
        "width_m": 7.0,
        "source_url": "https://www.deesideglidingclub.co.uk/assets/pdf/Site-briefing-for-visiting-light-aircraft-pilots-to-Aboyne-Airfield-May-2024.pdf#page=1",
        "evidence": "Club briefing labels runway 09/27S tarred 540 x 7 m.",
    },
    "w452493012": {
        "width_m": 17.5,
        "source_url": "https://www.brgc.co.uk/risk-assessment/",
        "evidence": "Bognor Regis Gliding Club site guidance calls the tarmac runway 17.5 m wide; OSM way is ref 05-23 and about 601 m long.",
    },
    "w35127206": {
        "width_m": 18.0,
        "source_url": "https://www.hintonairfield.co.uk/",
        "evidence": "Hinton Airfield operator requests visitors use runway 06/24, 700 m x 18 m; this is the local paved OSM runway way (736 m).",
    },
    "w25439920": {
        "width_m": 130.0,
        "source_url": "https://assets.publishing.service.gov.uk/media/5f69d8648fa8f50763644e7f/AAIB_Bulletin_5-2020_Hi_Res.pdf#page=71",
        "evidence": "AAIB airfield information identifies Gransden Lodge grass runway 22 as approximately 1,400 m x 130 m; local OSM runway 04/22 is approximately 1,383 m.",
    },
    "w140174353": {
        "width_m": 46.0,
        "source_url": "https://www.yorkglidingcentre.co.uk/wp-content/uploads/2024/05/Rufforth-WEST-Information-for-Visiting-Pilots-Updated-May-2024.pdf#page=3",
        "evidence": "York Gliding Centre lists runway 17/35 as 1200 x 46 m asphalt; local OSM centreline is the 1270 m north-south runway.",
    },
    "w140174333": {
        "width_m": 46.0,
        "source_url": "https://www.yorkglidingcentre.co.uk/wp-content/uploads/2024/05/Rufforth-WEST-Information-for-Visiting-Pilots-Updated-May-2024.pdf#page=3",
        "evidence": "York Gliding Centre lists 23W as a 632 x 46 m runway, with 358 m asphalt and 274 m grass; local OSM ref 05/23W is the 336 m paved segment.",
    },
}


__all__ = ["WIDTHS"]
