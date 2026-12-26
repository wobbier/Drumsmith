"""The late shift. A desk, phone and chair share a metre scale with the performer's IK goals."""
from story_afterlife_people import actor, arm, clip, ftrack

VENUE = "StoryRadioStation"


def write_clips():
    def loop(name, frames, tracks):
        clip(VENUE, name, frames, [
            ftrack(key, [(round(i * frames / (len(values) - 1)), value) for i, value in enumerate(values)], "SmoothStep")
            for key, values in tracks.items()])

    # Keep the receiver against the ear. The free hand crosses the pledge pad.
    loop("OnThePhone", 106, {
        "Mouth": [0, .48, 0, .28, .1, .55, 0, 0, 0, .3, 0],
        "Nod": [4, 9, 4, 11, 4],
        "LeftArm.Hand": [(-.25, .81, .44), (-.38, .79, .49), (-.29, .8, .39), (-.25, .81, .44)]})
    loop("Writing", 68, {
        "HeadTurn": [-5, -3, 16, 9, -5],
        "Nod": [16, 22, -5, 10, 16],
        "RightArm.Hand": [(.1, .79, .44), (.24, .79, .44), (.13, .8, .43), (.27, .79, .4), (.1, .79, .44)]})
    loop("Bounce", 60, {
        "Crouch": [.07, 0, .07, 0, .07],
        "Side": [-6, -1, 6, 1, -6],
        "RightArm.Raise": [68, 107, 65, 110, 68],
        "RightArm.Elbow": [76, 43, 64, 31, 76]})
    loop("Jump", 30, {
        "Crouch": [.015, 0, .12, 0, .015],
        "RightArm.Raise": [172, 139, 96, 154, 172],
        "LeftArm.Raise": [155, 123, 85, 133, 155],
        "Mouth": [.8, .55, .08, .8]})
    loop("Faders", 94, {
        "HeadTurn": [4, -18, 6, 25, 4],
        "Nod": [14, 8, 18, 6, 14],
        "LeftArm.Hand": [(-.24, .82, .41), (-.31, .84, .54), (-.24, .82, .38), (-.24, .82, .41)],
        "RightArm.Hand": [(.14, .85, .47), (.27, .83, .37), (.21, .86, .57), (.14, .85, .47)]})
    loop("CountIn", 82, {
        "HeadTurn": [0, -22, -22, 0, 0],
        "RightArm.Raise": [96, 115, 76, 91, 96],
        "RightArm.Elbow": [57, 25, 12, 43, 57],
        "Mouth": [0, .35, 0, .15, 0]})


def person(s, parent, name, who, variant, pos, yaw, action, speed=1):
    seated = action in ("Faders", "OnThePhone", "Writing")

    def desk(p):
        return arm(hand=p, fingers=(0, 0, 1), palm=(0, -1, 0))

    if action == "Faders":
        pose = dict(Bow=15, LeftArm=desk((-.24, .82, .41)), RightArm=desk((.14, .85, .47)))
    elif action == "OnThePhone":
        pose = dict(Bow=3, HeadTilt=4, LeftArm=desk((-.25, .81, .44)),
                    RightArm=arm(hand=(.17, 1.28, .13), pole=(1, -1, .4), palm=(-1, 0, 0), fingers=(0, 1, 0), grip=.66))
    elif action == "Writing":
        pose = dict(Bow=11, LeftArm=desk((-.26, .8, .43)), RightArm=desk((.1, .79, .44)))
    elif action == "CountIn":
        pose = dict(LeftArm=arm(14, 12, 64), RightArm=arm(95, 19, 54))
    else:
        pose = dict(LeftArm=arm(19, 28, 73, grip=.75), RightArm=arm(100, 24, 68, grip=.5))
    dancing = action in ("Jump", "Bounce")
    marker = actor(s, parent, name, who, variant, pos, yaw, stance="Seated" if seated else "Standing", SeatHeight=.55,
                   motion=f"Assets/Venues/{VENUE}/Motion/{action}.sequence", speed=0 if dancing else speed, **pose)
    if action == "OnThePhone":
        receiver = s.prop("Receiver", marker, "Assets/Models/Venue/PhoneReceiver.obj", (.13, 1.26, .124))
        receiver.components[0]["Rotation"] = [55, 0, 0]
    if dancing:
        marker.add({"Type": "VenueBeat", "SyncSequence": True, "Every": 1 if action == "Jump" else 2,
                    "Offset": [0, .19 if action == "Jump" else 0, 0], "Nod": 10, "Phase": round((speed - .8) * .6, 2)})
    return marker
