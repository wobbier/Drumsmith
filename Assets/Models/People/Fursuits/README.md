# Fox fursuit

[Seated drummer](../../../../Art/People/Fursuit_01/Seated.jpg) · [Full body](../../../../Art/People/Fursuit_01/FullBody.jpg) · [Turnaround and colors](../../../../Art/People/Fursuit_01/Turnaround.jpg) · [Backyard lighting test](../../../../Art/People/Fursuit_01/InEngine.jpg)

`BodyType1_Fursuit_01.blend` and `BodyType1_Fursuit_01.fbx` contain the same T-posed
character. The suit is original geometry on the shared `BodyType1` armature from
`BodyType1_Variants.blend`. It has 7,170 triangles and stands 2.04 m to the ear tips.

The thigh padding wraps over the knee when the drummer sits. Each thigh
pulls slightly on its side of the waist while the center seam stays on the
pelvis. The narrower strip of fur below the color band takes the bend.
The back of the boot follows the heel as it lifts, with four rounded toes
on the pedal and a [triangular sole pad](../../../../Art/People/Fursuit_01/Soles.jpg).
The torso, shoulders and legs share vertices. The sleeve bends across several
loops at the elbow. The hand pads follow the palm and individual finger joints.

The [seated comparison](../../../../Art/People/Fursuit_01/Seated.jpg) shows
Ember in Blender and Onyx in the Backyard with extra fill lighting. The
[standing profile](../../../../Art/People/Fursuit_01/Comparison.jpg) and
[deep crouch](../../../../Art/People/Fursuit_01/Crouch.jpg) show earlier
versions of the digitigrade padding.

The mask has [recessed eyes](../../../../Art/People/Fursuit_01/Eyes.jpg).
The socket centers are 160 mm apart and turn 33° toward the temples. Each
white eye cup is 26 mm deep at the outer rim. The liner tapers at the
bridge and disappears behind the muzzle when seen head-on. The iris sits
at the back of the cup, so the view through the opening gives the follow-me
effect without a camera target.

Nine extra joints drive the suit. The [singing preview](../../../../Art/People/Fursuit_01/Singing.gif)
shows how `FoxJaw` swings the chin and tongue up to 22° from a resting smile.
The palate, upper fangs and microphone target stay with the muzzle.
The cheek lining stretches between the head and jaw behind the fangs,
leaving the tongue visible from the side.
The [singer on stage](../../../../Art/People/Fursuit_01/Vocals.jpg) follows
vocal notes or timed lyrics. Other members can sing their backing parts in
the suit.

The [motion preview](../../../../Art/People/Fursuit_01/Motion.gif)
shows a sample wave with the same springs as the game.
`Performer::UpdateFur` runs after posing.
Damped springs flex both ears and the forelock, and the tail tip trails its
base. The motion resets on seeks and long frame gaps. Allow about 0.65 m
behind the feet for the resting tail. The other joints let the wearer hide
the scarf, bolt and cuffs independently of the body mesh.

## Playing as the fox

In the hideout, open **The Band**, pick yourself or a hired member,
then select **Body 9 of 9**. Cycle **Skin** to start with one of
[twelve presets](../../../../Art/People/Fursuit_01/Skins.jpg). **Hair**, **Eyes**
and **Scarf** each offer ten colors. Set any row to **Match skin** to use
the preset's color for that detail. A color you choose stays put when you
change skins.

* **Glasses** starts at **None**. Choose [**Flat top**, **Round**, **Browline**,
  **Aviator** or **Rectangle**](../../../../Art/People/Fursuit_01/Glasses.jpg).
  All five have black frames and open rims so you can see the eyes.
* **Neck** offers **Scarf + bolt**, **Plain scarf** or **None**. Taking
  the scarf off hides its color row and keeps the chosen color for later.
* **Cuffs** offers **Match skin**, **Gold**, **Silver**, **Rose gold**,
  **Black** or **None**. A metal finish also colors the lightning bolt.
  With the cuffs off, the bolt uses the preset metal.

Choose **Keep It** to save this member's look for the hideout and the stage.

[Character picker](../../../../Art/People/Fursuit_01/Roster.jpg) · [Earlier stage test](../../../../Art/People/Fursuit_01/OnStage.jpg)

## Using the fox in a venue

Set these fields on a [VenueFigure](../../../../Docs/Venue-Authoring.md#venuefigure).

```json
{
    "Type": "VenueFigure",
    "Character": "Assets/Models/People/Fursuits/BodyType1_Fursuit_01.fbx",
    "Atlas": "Assets/Models/People/Fursuits/BodyType1_Fursuit_01_A.png"
}
```

The PNG letters follow the picker order.

| 1–4 | 5–8 | 9–12 |
| --- | --- | --- |
| A · Ember | E · Sakura | I · Cherry |
| B · Glacier | F · Lagoon | J · Static |
| C · Violet | G · Honey | K · Mocha |
| D · Onyx | H · Matcha | L · Neon |

Keep the PNGs beside the model. This subfolder keeps the suit
out of the automatic band and crowd pool, which uses the Polygon Town atlases.

## Rebuilding

From the repository root, run `blender -b --python Game/Tools/MakeFursuit.py`.
This writes the Blender file, FBX, twelve PNGs and
`Game/Source/Venue/FursuitSkins.generated.h`. Edit the presets in
`MakeFursuit.py` so the PNGs and the customizable palettes stay in sync.
The letter keys are part of saved skin names.

Run `blender -b --python Game/Tools/MakeFursuitGlasses.py` to rebuild the
five frame meshes from their outlines. The tool reads the head pivot from
the suit's Blender file. Each OBJ uses `Glasses.mtl` and follows the posed
head as a single rigid piece.
