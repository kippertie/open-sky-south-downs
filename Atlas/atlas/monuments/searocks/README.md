# Coastal landmark geometry survey

This directory contains the reproducible survey builder. It reads the existing local Atlas layer tiles, cached county OSM PBFs and CEH merged 1 m DTM/DSM. It does not fetch data. Its outputs are written to `$XC_CACHE/monuments/searocks` (default `cache/monuments/searocks`).

Run from the Atlas checkout:

```sh
python -m atlas.monuments.searocks.survey
```

The script writes a BNG catalogue, two queryable GeoPackages, CEH profile CSV, and metric-axis diagrams. It is intentionally an evidence pack; it does not make scenery meshes or infer an unseen underside from a surface raster.

## Durdle Door finding

The local OSM extract has a named `natural=arch` node 211011706 at BNG **380506.812, 80201.585**. It lies inside the nearby `natural=bare_rock` area 521643932, with a mapped footprint of about **2,085 m²** and oriented envelope about **107 by 32 m**. That footprint has no interior ring, so it supplies a rock-mass location but no hole outline. All 2,075 raster cells inside that footprint have paired DTM/DSM data: the DTM ranges **−1.754 to 38.930 m ODN** (median **15.153 m**), and DSM **0.940 to 39.147 m ODN** (median **17.776 m**). Those extrema span land and near-shore cells. Adjacent bare-rock area 521643934 has 3,660 paired cells, with DTM range **−1.653 to 43.857 m ODN** and DSM range **0.806 to 43.932 m ODN**. They constrain the local visible surface only.

At Old Harry, exposed-surface polygon 1060589400 is about **1,357 m²** and contains the named OSM anchor; its 1,351 paired cells range **−1.012 to 23.241 m ODN** in the DTM and **0.489 to 23.251 m ODN** in the DSM. Mupe Rocks polygon 29200057 is about **3,203 m²**. It has 3,206 valid DTM cells (range **−2.832 to 23.414 m ODN**) and 2,981 DSM cells (range **0.873 to 23.581 m ODN**). These are the broad OSM `natural=bare_rock` footprints and raster surface heights, not a surveyed vertical stack model.

Two nearby cliff ways, 260821348 and 260821349, have nearest endpoints at **(380580.389, 80195.172)** and **(380607.572, 80194.325)**. Their 27.196 m endpoint separation is a split in the mapped linework. It is not the arch span: OSM way 260821347, also `natural=cliff`, follows the same trace continuously through the endpoints and has an intermediate node at **(380594.51, 80193.86)**. The arch node is about 87 m west of the split midpoint.

Paired CEH surface cells exist in the immediate vicinity. The 33 by 17 m spot window around the trace midpoint has 45 sampled cells; its DTM range is **1.957–43.126 m ODN** and DSM range **2.053–43.111 m ODN**. The E–W and N–S profiles show the mapped land surface and steep coastal relief, but no visible underside return. These values do not establish vertical aperture clearance, width, or tunnel direction. The continuous cliff trace and displaced arch marker mean the 27.2 m split must not be used as a clear-span constraint. An independently verified side-view / opening outline is still needed for an actual carve.

The 1 m DTM and DSM do not have identical raster origins. The builder reads each by BNG coordinates before comparing them. The site coverage fractions in `catalogue.json` refer to each square search window (side = twice its stated radius), not just the named stack footprint. Current paired coverage is partial for several sea-side windows; Nefyn has no valid cell in the local CEH cache. Treat maximum elevations as terrain context, not feature heights.

## Landmark coverage

- **Dorset:** Durdle Door, Man o’ War Cove, Stair Hole, Lulworth Cove, Bat’s Head, Mupe Bay/Mupe Rocks, Old Harry Rocks and an explicitly approximate Pinnacle/Little Pinnacle neighborhood marker. The local exposed-surface layer includes OSM area 29200057 at Mupe Rocks and area 1060589400 at the Old Harry anchor. Their base classes are broad exposed-surface classes, so the polygons are useful for layout/context but do not identify an exact named stack by themselves.
- **West Wight:** Freshwater Bay, Mermaid Rock and Stag Rock; OSM coastline geometries for Mermaid Rock (way 445480222) and Stag Rock (way 445480224) are retained directly. St Catherine’s Point is included as a rocky headland/cliff context.
- **Nefyn:** local named anchors for Nefyn and Porth Dinllaen plus nearby cliffs, exposed surfaces and foreshore. No named standalone stack geometry was found in the local layers; the current CEH cache has zero valid coverage there.

`coast-evidence.gpkg` layer `mapped_coast_evidence` contains clipped local layer geometries with their feature code and source ID. OSM classes 27, 46 and 49 mean, respectively, mapped natural cliffs, water, and broadly classified exposed surfaces (sand/beach/bare rock/scree/shingle); class 49 is not a “stack” class. OS OpenMap Local classes 78 and 79 are tidal water and foreshore. Geometries are clipped to the per-site search window, so source shapes can be shortened at the crop edge. `named-osm.gpkg` contains selected named OSM nodes and named coastline ways with tags sufficient to identify them. `catalogue.json` stores bounds, BNG anchors, local source IDs, interpretation notes, DTM/DSM coverage and derived measurements.

The approximate Pinnacle neighborhood coordinate **(405251.57, 81958.87)** is used only to retrieve nearby evidence and draw a hollow marker. The National Trust walk map names The Pinnacles/Pinnacle stack, but the local vector layers did not provide an independently named stack footprint at that location. The approximate neighborhood point follows the community location marker on the [Wikimedia Commons category map](https://commons.wikimedia.org/wiki/Category:The_Pinnacles_(Old_Harry_Rocks)); no image or map geometry was copied. Do not consume that marker as a precise rock centre or footprint.

## Data credits and terms

- © OpenStreetMap contributors. Selected geometry and tags are from the locally cached regional extracts and are redistributed under the Open Database Licence 1.0. The OSM-derived layers must retain attribution and ODbL terms: [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright).
- OS OpenMap Local TidalWater/Foreshore source geometries are Crown copyright and database right, used under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/). Product page: [OS OpenMap Local](https://osdatahub.os.uk/downloads/open/OpenMapLocal).
- Paired 1 m merged DTM/DSM is from the UK Centre for Ecology & Hydrology Environmental Information Data Centre dataset [Merged LiDAR composite DTM/DSM for England and Wales](https://catalogue.ceh.ac.uk/documents/34443359-64c0-4909-9f27-bb5d47f1153f), DOI [10.5285/34443359-64c0-4909-9f27-bb5d47f1153f](https://doi.org/10.5285/34443359-64c0-4909-9f27-bb5d47f1153f), under OGL v3. Heights in exports are metres ODN; stored raster values are millimetres.
- Public place-name/feature cross-checks: [Jurassic Coast site description](https://www.jurassiccoast.org/dbimgs/Appendix-1-Significance-and-description-of-the-Site-and-Setting.pdf); [National Trust Old Harry Rocks walk map](https://www.nationaltrust.org.uk/visit/dorset/studland-bay/old-harry-rocks-walk); [Visit Isle of Wight Freshwater page](https://www.visitisleofwight.co.uk/explore/villages/freshwater); and [British Geological Survey Nefyn Bay case study](https://www.bgs.ac.uk/case-studies/nefyn-bay-north-wales-landslide-case-study/). These sources were used for names and regional context, not copied geometry or imagery.

Generated diagrams are original plots from the local geometries and height rasters. They use metric BNG axes. The CSV profiles retain one-metre samples through the local trace midpoint, with nodata cells left blank.
