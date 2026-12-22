# Bellwoods models

## People

The platform cast uses the project's licensed Synty POLYGON Town characters.
`Game/Tools/MakeCrowdPieces.py` cuts the body pieces under
`Assets/Models/People/Crowd/<Body>/` from `Assets/Models/People/BodyType1_<Body>.fbx`.
`Tools/Venues/story_subway_people.py` reuses those pieces directly where possible
and writes local variants for clothing changes or bent limbs. Suffix numbers on
arms and legs give the elbow or knee bend in degrees. The MTL files resolve the
shared clothes atlases through the logical `Assets/Models/Venue/` root.

| Local variant | Town atlas | Role |
|---|---|---|
| `Mother_02_02_B_*` | `PolygonTown_02_B.png` | Commuter in the mustard scarf |
| `Daughter_01_01_A_*` | `PolygonTown_01_A.png` | Child beside the bucket |
| `Son_01_03_B_*` | `PolygonTown_03_B.png` | Child with the scooter |
| `Mother_01_04_A_*` | `PolygonTown_04_A.png` | Mum watching and clapping |
| `Son_01_01_A_Legs_79` | `PolygonTown_01_A.png` | Commuter asleep on the bench |

Mum's walk uses the skinned character and the foot placements in
`Tools/Venues/story_subway_steps.py`. The stationary poses take over at the two ends.

## Station and rolling stock

- `Art/Venues/StorySubway/Train.blend` is the editable source for the six `Train*.obj` parts. Its exporter uses the shared Town palette. The game applies the line colour, destination and head or tail lamps when it assembles each car.
- `Tools/Venues/story_subway_concourse.py` generates the Night Owl counter, fare booth, gates, seats, bin and vending machine. `Concourse.mtl` uses the shared Town atlas.
- `story_subway_ironwork.py` builds the arches, conduits, clock, brass pitch inlay and case hardware. `story_subway_bags.py` adds the cart, luggage, scooter, lunchbox and clothing details. Both use the generated `Foundry.png` palette.
- `make_story_subway.py` assembles the set from these models, shared props and engine primitives. `story_subway_textures.py` draws the station finishes, signs, mural, transfer and other printed details.

See [the venue report](../../../../../../Art/Venues/StorySubway/REPORT.md) for export and rehearsal steps.
