# Venue generation audit comparison

The two audits agree on six problems in the authoring workflow. The second audit found two failures worth fixing first. The earlier audit makes a stronger case for verifying each fix through repeatable gameplay captures. [Earlier audit](../Docs/Venues/Venue-Generation-Audit.md) · [Second audit](Venue-Generation-Priorities.md)

## What the comparison changes

| Area | Finding |
|---|---|
| Story cameras and capture | All 65 campaign songs request a shot, but the story exporter drops the choice. Radio Station’s hand-positioned preview shows the pledge window even though gameplay schedules zero story shots. In a stand-in chart test, changing one camera tag made the director cut there at 4.02 seconds. Promote the earlier audit’s batch capture proposal into the camera fix. Record the actual cut with the highway visible and identify the scene revision. [Capture script](../Art/Venues/StoryRadioStation/batch3.sh) · [Story exporter](../Tools/Story/make_story.py) |
| Generated animation | The second audit found 23 Afterlife clip paths that received different timing or poses in one isolated rebuild. The three level files still reproduced byte-for-byte. Checking each clip as it is written would catch the conflict at its source. [Clip writer](../Tools/Venues/story_afterlife_people.py) |
| Story playback | The earlier audit is more precise about the shared Python helper. It already exposes `Unless`. The missing controls are `Play`, `Clock`, `SlowMotion` and speed. The Subway train should reach the same position through normal playback and a seek into the middle of its cue. [Generator helper](../Tools/Venues/venuegen.py) · [Runtime playback](../Game/Source/Venue/VenueShow.cpp) |
| Screens, crowds and cast | Both audits identify these limitations. Keep two requirements the earlier audit makes explicit. Drive-In needs to switch from artwork to a live feed on the same screen. Roller Rink needs to clear one crowd section on cue. These are separate capabilities from attaching the screen to its prop and preserving the orientation of seating areas. [Drive-In report](../Art/Venues/StoryDriveIn/REPORT.md) · [Roller Rink report](../Art/Venues/StoryRollerRink/REPORT.md) |
| Asset freshness | The second audit bundled texture freshness with broader importer work. Steel Mill documented four submitted previews using stale textures. Move the focused cooked-texture fix forward and schedule the larger importer changes separately. [Steel Mill report](../Art/Venues/StorySteelMill/REPORT.md) |

## Combined priority order

1. **Bind story cues to cameras and capture the result through gameplay.** Use Radio Station as the first acceptance case, then check shot coverage across all 65 songs. Review whether the subject remains legible behind the highway.
2. **Reject conflicting clip writes and validate sequence bindings.** Start with the 23 known conflicts and make the writer identify both callers when two different clips claim one path.
3. **Update the shared story helper and fix stale texture previews.** These can land independently. Verify the train’s position after a seek and verify that regenerating Steel Mill artwork updates the next preview.
4. **Profile hidden story branches, then suspend the expensive work.** Hell opens *Free Bird* with 2,323 of 2,860 entities behind closed gates, including all 523 beat markers. This makes it the first engine performance experiment. Target-hardware savings remain unmeasured.
5. **Add moving cameras and switchable screens, then cueable crowd sections and progression-aware cast.** Use the Basement CRT, Drive-In screen, Roller Rink floor and Steel Mill cameo as gameplay tests for those capabilities.

Retain the earlier audit’s longer-term proposal for explicit environment tracks. The runtime interprets flag names such as `alt_` and `cover_` directly in C++. The next venue that needs a new continuous effect is a practical opportunity to introduce an authored track. [Environment flag handling](../Game/Source/Venue/VenueShow.cpp)
