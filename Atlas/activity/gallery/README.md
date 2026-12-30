# Open Sky model inspection

Run `python3 activity/gallery/rebuild.py /path/to/unused/scratch` from the source tree on a Mac with the Apple C++ tools. The inspection runs without a flight, scenery installation or connection. The input is `subjects.json`, a list of 306 subjects with the actual seed, pose, season, camera and display parameters for each view. Run with `--prepare-only` for the shot lists alone.

Add `--photos` to render with Metal, write the standalone HTML file and a static folder, and verify the controls in isolated desktop and mobile-size Chrome sessions. This stage also uses Pillow and the Homebrew installation of libwebp. Use a separate scratch directory for each edition. Supply `--earlier /path/to/old/working/directory` to add the first angle from an earlier run for subjects that have an exact parameter match. No historical images are required for the current edition.

## What is measured

The production builders generate every model at its normal physical size in a fixed local coordinate frame. The comparison works on all 1,465 poses and angles in the catalogue and every production distance setting of each pose. The water surface hides immersed geometry in the silhouette test. Four orthographic masks show profile, front, oblique and upper outlines. Projection scale, centre and camera remain fixed across detail settings. Intersection over union compares each view against the top model and against the preceding one. Thin structures such as bicycle spokes and extended feathers can change the score disproportionately. Review moving sequences in context before deciding what to retain.

The 1,197 images in the gallery's distance selector repeat just the first pose of each subject. Enlarging the distant versions makes it easier to see what remains, but the display size is artificial. In flight the lens and object size determine which level appears. Triangle counts describe a single pose. They do not predict total frame time, scene density or terrain streaming speed.

The condition checker fails on invalid numbers, collapsed geometry, a missing view or an empty model. For an additional motion and placement test, use the group-specific checks under `activity`. The tools create files locally only.
