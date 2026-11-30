# Venue generation pipeline audit

Claude’s venue generators work around real limitations in live screens, crowd placement, and staged characters. Some compromises also come from instructions that predate engine improvements. The shared brief tells builders to keep show lights out of story groups, for example, but the runtime now dims grouped show lights. [Builder brief](../../Design/Story-Venues-Brief.md#L20) · [Show-light dimming](../../Game/Source/Venue/VenueShow.cpp#L1798)

## Scope

The audit followed the shared brief and Python generators through scene loading and the venue runtime, then compared the implementation with builders’ reports. Running `python3 Tools/Venues/check_venue.py Assets/Venues/Story*` passed all 16 story packages. The checker validates structure, asset references, markers, and light budgets. It cannot tell whether a train moves as intended, a screen follows its prop, or a preview reflects the last camera edit.rs or GPU measurements. [Venue checker](../../Tools/Venues/check_venue.py#L62)
 This audit used source and package checks. It did not include fresh rende
## Priorities

### 1. Bring the authoring tools and brief up to date with story playback

**Small effort.** Subway makes its train collapse toward a tunnel because its builder believed a story flag could only change scale. Food Court requested a way to end one state when a second flag arrives. The runtime already supports flag-triggered sequences, and the story helper already accepts `Unless`. Expose the runtime’s `Play`, `Clock`, `SlowMotion`, and speed settings in the helper, document a two-flag example, and verify grouped show lights in the template before updating the brief. Prove the change by translating the Subway train on cue and checking its position when a preview starts later in the song. [Subway report](../../Art/Venues/StorySubway/REPORT.md#L81) · [Food Court needs](../../Art/Venues/StoryFoodCourt/NEEDS.md) · [Generator helper](../../Tools/Venues/venuegen.py#L225) · [Story playback](../../Game/Source/Venue/VenueShow.cpp#L2430)

### 2. Add a shared batch capture workflow to venue preview

**Medium effort.** Builders wrote their own shell wrappers around the shared capture lock. Gardens never verified its wave in motion, and Roller Rink’s submitted rail shot predates its camera fix. Accept a list of song, cue time, and camera combinations, capture short frame sequences around cues, and record which scene revision produced each output. Retain the lock and share startup work where practical. Success means one command produces the final wide, drummer, and story shots plus a transition that can be inspected in motion. [Capture wrapper](../../Art/Venues/StoryDiveBar/capbatch.sh#L2) · [Gardens report](../../Art/Venues/StoryGardens/REPORT.md#L80) · [Roller Rink report](../../Art/Venues/StoryRollerRink/REPORT.md#L49)

### 3. Attach live screens to their markers and support source changes

**Medium effort.** The show constructs each screen under the venue root using a copied position and yaw. Basement consequently uses a painted still on its movable CRT. Drive-In hides a live screen behind a station card, and Stadium overlays separate emissive panels for story inserts. Keep the generated surface attached to its authored marker and reuse the existing feeds and screen material. First verify that the Basement CRT turns with its parent while carrying a live feed. Then switch Drive-In from artwork to the stage feed on the same surface. [Screen construction](../../Game/Source/Venue/VenueShow.cpp#L668) · [Basement needs](../../Art/Venues/StoryBasement/NEEDS.md) · [Drive-In report](../../Art/Venues/StoryDriveIn/REPORT.md#L100) · [Stadium report](../../Art/Venues/StoryStadium/REPORT.md#L87)

### 4. Preserve crowd-area orientation and make individual areas cueable

**Medium effort.** The loader reads marker yaw but converts the area’s four corners to axis-aligned bounds. The crowd uses yaw for facing and those bounds for placement. Gardens tiles corner seats with small squares. Roller Rink leaves its center permanently clear because the crowd cannot make way on cue. Stadium substitutes cards and screens for a stand clapping. Start by placing both mob and posed figures inside a rotated seating block. Then cue one section’s visibility independently. Local actions such as clapping can follow once cues can address an area. [Scene extraction](../../Game/Source/Venue/VenueScene.cpp#L346) · [Crowd placement](../../Game/Source/Venue/Crowd.cpp#L159) · [Gardens report](../../Art/Venues/StoryGardens/REPORT.md#L80) · [Roller Rink report](../../Art/Venues/StoryRollerRink/REPORT.md#L49) · [Stadium report](../../Art/Venues/StoryStadium/REPORT.md#L87)

### 5. Detect stale cooked textures during development

**Small to medium effort.** Steel Mill’s generator deletes cooked DDS twins when redrawing source art. Four submitted previews used stale artwork. The texture loader accepts an existing cooked file, and the export path checks for existence. Put dependency checking in the shared development texture pipeline while preserving cooked-only package loading. Verify that editing a PNG and rerunning preview shows the new artwork without generator-specific cleanup. This fix can land alongside priority 1. [Texture loader](../../Engine/Modules/Moonlight/Source/Graphics/Texture.cpp#L198) · [Export check](../../Engine/Modules/Moonlight/Source/Graphics/Texture.cpp#L542) · [Generator workaround](../../Tools/Venues/story_steel_mill_textures.py#L63) · [Steel Mill report](../../Art/Venues/StorySteelMill/REPORT.md#L63)

### 6. Share staged-character authoring and expose cast conditions

**Medium effort for a first slice.** Subway and Radio Station each assemble figure parts and generate clips. Event Horizon swaps three static conductor poses. Gardens and Steel Mill omit cameos conditional on a member being unselected. Start with a reusable figure built from existing parts, a pose or sequence, a held prop, and an optional cast condition. Verify one seated cameo against both lineup outcomes in gameplay and preview. That gives a concrete measure of how much venue-specific Python can be retired before investing in broader character animation. [Subway figures](../../Tools/Venues/story_subway_people.py#L142) · [Radio Station figures](../../Tools/Venues/story_radio_station_people.py#L91) · [Event Horizon report](../../Art/Venues/StoryEventHorizon/REPORT.md#L63) · [Gardens needs](../../Art/Venues/StoryGardens/NEEDS.md) · [Steel Mill needs](../../Art/Venues/StorySteelMill/NEEDS.md)

## Longer-term architecture

The show interprets flag prefixes such as `alt_`, `cover_`, and `clear_` as environment tracks. It separately maps literal `band_*` flags to poses. Each additional convention gives authors another behavior to discover in C++. When a new venue needs another continuously changing environment effect, use it to introduce an explicit authored track with a target, time, and value. Retain compatibility with existing flags. The priorities above come first because each addresses a documented visual compromise or repeated authoring task. [Environment flag parsing](../../Game/Source/Venue/VenueShow.cpp#L1663) · [Band pose mapping](../../Game/Source/Venue/VenueShow.cpp#L2491)

## First milestone

Deliver a Subway train that actually travels, a Basement CRT that turns while showing a live feed, and one repeatable command that captures both before, during, and after their cues. Together these exercise an existing playback capability, a runtime hierarchy fix, and the preview workflow future venue builders will use to verify both.
