# Open Sky – Great Britain

This cut runs three minutes at 50 fps. The 60 shots in britain.list are in edit order. Locations and chapter times are in locations.tsv. Each take uses a simulated clock and camera. The weather and task views drive the app's controls, and the field at 47 seconds carries the same camera movement through the cut from May to September.

## Record

Use a Mac with Metal and a matching Resources folder including the current shaders, national scenery, vehicles and map. Run these commands from the source root with R set to that folder. Use an empty working directory on a volume with enough free space for the RGB recording and exports. The inspection tool uses NumPy and OpenCV. The finishing tools require FFmpeg with x264 and libass.

```sh
make -C sky -j5 field-film film-sound
F=activity/film/greatbritain
python activity/film/record.py "$R" "$F/britain.list" rushes --mezzanine
python activity/film/continuity.py rushes --stills inspection
python "$F/finish.py" review rushes --versions clean
```

For a quick check, record to a separate destination with `--stride 0 --width 1280 --taps 1`. This takes three samples of each shot. Only full runs can be used with finish.py. The recorder also accepts a comma-separated list after `--takes`. Pass several complete take folders to finish.py in order to assemble shots from separate runs. It checks the timing, detail loading and texture coverage before encoding.

## Mix and deliver

The film uses an independently produced stereo score, a water recording and the simulator's own cockpit mixer. Supply original 48 kHz stereo 16-bit PCM WAV files lasting 180 and 21 seconds respectively. These media are kept separately from the simulator source.

```sh
sky/build/FilmSound "$R" cockpit.f32
python "$F/dub.py" score.wav water.wav cockpit.f32 final.wav
python "$F/finish.py" review rushes --versions film mobile --score final.wav
python "$F/finish.py" review --verify-only --score final.wav
```

The full and mobile versions have titles and embedded chapters. The clean master is silent and leaves off the title treatment. Keep the scenery and activity credits with exported copies.

## Phone edition

The 1080 × 1920 version uses the full three-minute clean master and the same uncompressed stereo mix. It follows a separate pan across each shot and sets new titles. The weather view, probe, map and legs are repositioned sections from each live frame of the desktop application. This presentation is specific to the film.

```sh
python "$F/portrait.py" "review/Open Sky - Great Britain clean.mp4" final.wav "review/Open Sky - Great Britain 9x16.mp4"
```

Check the 16–28 s and 60–76 s sequences again if the desktop interface changes. The crop marks depend on the original pixel positions of the controls.
