# Life in the landscape

The Mac app reads the national activity layer in `Contents/Resources/Activity`. The 17 binary files store networks, survey counts, habitat, seasonal weights, fit corrections and sets of routes. The actual meshes, level changes, poses and movement are built in the simulator. The four notices identify the sources. The folder occupies about 795 MB, including the notices.

* [Roads](roads/README.md) covers the flow samples, daily variation, the treatment of divided roads, vehicle lengths and [body profiles](roads/composition/body-profiles.md). See [railways](roads/rail.md) for the passenger, freight and steam vehicles.
* [Water](water/README.md) covers watercraft and site choice. [Air](air/README.md) describes the aggregate civil movement studies. Neither recreates the journey of a named vehicle or person.
* [Birds](birds/README.md), [grazing](grazing/README.md) and [trails](trails/README.md) describe regional and seasonal encounters, pasture checks and movement.
* [Worksites, events and club grounds](places/README.md) documents staged action and fitting to real ground. [Homes](residences/README.md) covers the wall edges, paths and planted areas.
* [Model gallery](gallery/README.md) explains how to reproduce the inspection views. [Britain in Motion](film/README.md) gives the camera sequence and editing tools. [Data files](credits/README.md) maps the runtime inputs to their producers.

## Limits

These are estimates of activity. A simulated count is not a live count. The scenery does not model a full junction controller or a dispatch timetable. A moving vehicle can overlap another, especially at a merge or a crossing. Sparse path or water mapping limits the routes available. Field cover, livestock use and scheduled outdoor activity are plausible choices for an area. Visibility, camera distance and graphics load affect which details survive in flight.

## Rebuilding the Mac app

An installation of this build already contains the data. Follow the [source kit instructions](../README.md) with the whole installation as the input. The builder checks the activity list and file digests before signing. For a development upgrade from 280709, supply the separate matching Activity directory with `ATLAS_ACTIVITY=/path/to/Activity` in the environment and select the previous complete signed app as the resource input. Always specify a different destination. A source checkout alone does not include the national binaries.

Developers changing the production inputs should retain the source credits, update the corresponding format checks and regenerate `sky/Tools/activity-sha256.txt` after validating the resulting layer. The inventory is intentionally specific to this build.
