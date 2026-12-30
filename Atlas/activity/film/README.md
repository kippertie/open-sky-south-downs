# Britain in Motion

The 96 second cut contains 41 separate camera passes. [The shot list](locations.tsv) gives the edit points and place names. The cameras run in the simulator. A sailplane pass uses the glider flight model with a simple bank controller. Timing is real time. The 50 fps master averages three actual scene samples over 10 ms in linear light. The simulator's normal graphics settings and in-flight frame rate are independent of this offline recording.

## Record

Use a Metal-capable Mac with the full resource set, the Apple build tools, FFmpeg with libx264 and libass, and Python with OpenCV and NumPy for inspection. Allow about 25 GB for a new master and additional space for the finished films. Keep the temporary working folders local.

```sh
make -C sky -j5 field-film
R="/Volumes/Scenery/Open Sky Atlas.app/Contents/Resources"
python activity/film/record.py "$R" activity/film/britain.list rushes
python activity/film/continuity.py rushes --stills inspection
python activity/film/finish.py review rushes --versions clean
```

Use a fresh capture folder for each pass. Add `--takes Daybreak,Afterglow --preview --width 1280 --stride 0 --taps 1` to the recording command for just three inspection frames per shot. The continuity and final editing tools require full-rate recordings. They also accept complete reels. Run continuity on each reel individually, then supply the ordered reel folders to the editing tool in place of `rushes`. Their combined shots must match the list.

The clean edition has no titles, fades or audio. Select `--versions film mobile` for the title treatments at 1440p and 720p. Both default to silence. If you have a matching original score, append `--score /path/to/score.wav`. The mix expects a 96-second stereo PCM source at 48 kHz with more than 4.3 dB peak headroom. The score is kept separately. The video files contain a chapter for every shot. Avenir Next and Georgia are used for the opening and closing titles.

## Camera file

Each line gives the shot name, British National Grid easting and northing, relative altitude, heading, pitch, horizontal field of view, ordinal date, UTC hour, scene mode, centre time, absolute height, duration, three components of camera velocity, focus distance, three components of subject velocity, horizontal orbit, pan, pitch change, initial bank at the midpoint and bank change. The axes are east, north and up. Distances are metres, clock values other than UTC hour are seconds and angles are degrees. An absolute height below −1,500 selects the relative height. A zero focus distance disables the orbit. The flight mode F also takes glider heading, bank and two offsets from the centre of the view. Other letters choose scene presets for road, water, altitude, weather and wildlife. See [FieldFilm.mm](../../sky/Tests/FieldFilm.mm).

The recorder logs camera position, detail availability and timing for each output frame. The continuity check compares adjacent reduced frames within each shot. It reports the largest change, the frame number, the ratio to the median change and the proportion of near-black or near-white samples. A spike can be a legitimate move. Inspect the full footage before deciding whether to repeat a shot.
