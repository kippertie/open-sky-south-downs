# Beach huts and cabins

The fronts come from individually mapped polygons in the holiday structure
index (© OpenStreetMap contributors, ODbL). Long undivided polygons give
no evidence for how many doors there are. We skip those, pitch points,
caravan parks, and small areas without usable rectangles. Only on Mudeford
Sandbank does the selection include the mapped cabins as well as beach huts.

For a fresh build use `python -m atlas.monuments.seafront.huts --final` in the
provisioned survey environment. Add `cache/monuments/huts` to the region
merger. The test cache is for repeated art passes while the terrain stays
fixed. Run `python -m atlas.monuments.seafront.overlap` to check for surviving
generic buildings. The local geometry file contains no addresses.

The fitter samples the simulator coast in four directions, reconciles the
results along the row and fits the plinth to the terrain. For raised entrances
it probes the ground in front of each possible stair, then checks the treads
against surrounding huts and other flights. Steps and rails are visual detail.
The simulator uses the hut itself for contact checks.

* [Brighton & Hove City Council, beach hut specifications, p. 2](https://www.brighton-hove.gov.uk/sites/default/files/2022-01/Beach%20Hut%20Specifications.pdf#page=2)
  supplied the local dimensional and colour reference. The small square hut,
  green boarding over a red base and possible vertical two-colour door design
  inform the Hove treatment.
* [Mudeford design statement, p. 8](https://beachhouse.cafe/wp-content/uploads/2022/03/Design-Statement.pdf#page=8)
  informed the gabled cabins and choice of coastal colours on the spit.

All geometry and surfaces are generated locally. Colours are approximate.
Individual joinery, loft lights, shutters, paint wear, braces, steps and
entrance layouts are inferred. No photographic imagery or drawings are
included from the references.
