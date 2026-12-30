# Open Sky – Great Britain

This folder holds the 4 minute 40 second cut and the separate 54.62 second G-CHIG film. They share the simulator and the 50 fps delivery format. `locations.tsv` lists 85 chapters. `britain.list` contains the corresponding source cameras, including transition handles and the other season. The two cuts use no flight logs, real cockpit images, real video, downloaded map imagery or chart files as picture plates.

## Capture

Work at the top of the source tree on a Mac. Set R to the Contents/Resources folder of the installed application corresponding to the source (280711 for the finished private films and 280712 for the road correction) and D to a fresh working directory on a fast disk. Install FFmpeg with x264 and libass, Python 3.12, NumPy, SciPy and OpenCV. Titles use Georgia and Avenir Next. No audio device is opened.

```sh
F=activity/film/edition
mkdir -p "$D"
make -C sky -j5 field-film film-sound
python activity/film/record.py "$R" "$F/britain.list" "$D/HD" --width 2560 --taps 2 --negative
python activity/film/record.py "$R" "$F/britain.list" "$D/V" --width 1080 --portrait --taps 2 --negative
python activity/film/record.py "$R" "$F/britain.list" "$D/largeHD" --takes Slindon,KirkbyOver,LlynRed --width 3840 --taps 3 --negative
python activity/film/record.py "$R" "$F/britain.list" "$D/largeV" --takes Slindon,KirkbyOver,LlynRed --width 1728 --portrait --taps 3 --negative
```

The editor also accepts several disjoint reels per aspect ratio. Keep the May and September takes together. The original production split the reels to rehearse and retake short sections. It used two shutter samples at Lasham and on the ground-activity reel, one on airborne and time-lapse scenes and three for the final cricket, quarry and bus inserts. Screen recordings use a single time sample so type stays sharp. The commands above apply two samples across all other scenes for a simpler rerender. Use `--stride 0 --preview` without `--negative` for three quick frames of each scene. Such checks will not pass the final edit's frame count requirements.

Both landscape and portrait views are rendered directly by the simulator. The projection normally holds horizontal field of view fixed and computes the visible height from the aspect ratio. Selected cockpit views use a tighter native lens. Flight controls and weather windows reflow separately. The task planner and weather changes are actual app views driven by scripted input. The moving May and September takes have matched walkers, lens and camera timing. The final three sunset shots share extra handles outside their chapter boundaries.

## Sound and assembly

The private preview uses three original WAV files generated with Sound. Set DAWN to the 96-second cue, FLIGHT to the 180-second cue and WATER to the 21-second wash. Those recordings are separate from the code kit. The mix takes signed 16-bit stereo at 48 kHz. You can supply other original recordings of the same lengths. The aircraft track comes from the simulator. The final assembly also accepts a separately prepared 280-second stereo WAV at 48 kHz.

```sh
sky/build/FilmSound "$R" "$D/flight.f32" extended
python "$F/sound.py" "$DAWN" "$FLIGHT" "$WATER" "$D/flight.f32" "$D/dub.wav" "$D/HD"
python "$F/assemble.py" "$D/prints" HD "$D/dub.wav" "$D/HD" --supersample "$D/largeHD"
python "$F/assemble.py" "$D/prints" V "$D/dub.wav" "$D/V" --supersample "$D/largeV"
python "$F/assemble.py" "$D/prints" HD "$D/dub.wav" --verify
python "$F/assemble.py" "$D/prints" V "$D/dub.wav" --verify
python "$F/credits.py" "$R" "$D/prints"
```

The master is 2560 × 1440, the lighter landscape file 1280 × 720 and the vertical edition 1080 × 1920. The 1440p clean print is silent with all in-simulator controls intact. Keep the accompanying credits with any copy. All four editions have 14,000 video frames, matching chapter boundaries and a front-loaded MP4 index. The archive's visual review should include camera exposure changes, launch contact and shadow motion in addition to a full file decode.

## G-CHIG

The separate film has 11 shots. The last two runway views run continuously through rotation. Shutdown and the exterior view use the same timed motor command. The last turns of the propeller are visible as the camera moves forward. The cockpit and exterior sound passes run the actual engine and airflow model and are balanced for close recording. No third-party recordings are needed.

```sh
python activity/film/record.py "$R" "$F/tourer.list" "$D/IG" --width 2560 --taps 2 --negative
sky/build/FilmSound "$R" "$D/ig.f32" touring
python "$F/tourer.py" "$D/ig.f32" "$D/ig-prints" --camera "$D/IG"
python "$F/credits.py" "$R" "$D/ig-prints" --tourer
```

Render into fresh folders. The assembly checks shot manifests, terrain residency, frame totals, colour metadata, chapter times and audio lengths. Keep personal reference material and working renders outside the source archive.

## Selective recuts

Use `recut.py` and `mux.c` to replace complete shots in the 85-chapter Extended master with matching new simulator captures. The media is separate from the source. Build the joiner with `cc mux.c -o splice $(pkg-config --cflags --libs libavformat libavcodec libavutil)`. Run `python3 recut.py --help` for the arguments. The source and insert must use the same H.264 settings and frame clock. The joiner keeps the original sound. The verification pass compares each encoded frame to its source and checks chapter starts. Only use `--resume` with previously encoded inserts for this exact cut.
