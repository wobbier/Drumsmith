# Bellwoods playback checks

The two departures use `VenueStory` in `Play` mode. Each six-second clip moves both cars, their passengers, six window lights and eight floor highlights together. The cars stay full size as they enter the tunnels. Mum's separate `Downstairs` clip starts on the westbound cue.

For a silent review, add these arguments to a game launch or a Havana play session with a loaded track.

```sh
--play-track 0 --venue-only --no-ui --venue StorySubway --story s02-busking \
  --story-song 2 --story-cue-at 10 --venue-capture-from 13.18 --highway-log
```

Keep the test cue at 10 seconds and vary the song and capture start.

| Song | Start in seconds | Expected result |
|---|---:|---|
| 2 | 7 | Both trains start at rest. At 10 the shot follows Harbour as it accelerates to the right. |
| 2 | 13.18 | Harbour starts 3.18 seconds into its move. Westway stays parked. |
| 3 | 12.8 | The family fills the frame. Mum watches from the stairs. |
| 4 | 12.36 | Harbour stays gone. Westway and Mum are both 2.36 seconds into their moves. |
| 5 | 1 | Both trains are gone, Mum is clapping, and the invitation has yet to appear. Use `--venue-shot spot:platform-wide` to check the clock and board. |
| 5 | 13.75 | The transfer and loonie fill the frame. |

The supplied cue time is a preview override. The campaign uses the existing cues in `s02-busking`.
