"""Play the original four-part character loops on the Town skeleton."""
from story_afterlife_people import actor, arm, clip, ftrack, leg


def regular(s, parent, venue, label, body, atlas, pos, yaw, role, seconds, keys, bends,
            seated=False, speed=1., height=1., beat=None):
    """Spine, head and shoulder Euler keys in fractions of a loop. The marker
    and its animation live below the same story gate as the original figure."""
    end = round(30 * seconds)
    poses = [(round(t * end), torso, head, left, right) for t, torso, head, left, right in keys]
    poses.append((end, *poses[0][1:]))
    tracks = []
    for joint, fields in enumerate((("Bow", "Turn", "Side"), ("Nod", "HeadTurn", "HeadTilt"),
                                    ("LeftArm.Raise", None, "LeftArm.Spread"),
                                    ("RightArm.Raise", None, "RightArm.Spread")), 1):
        for axis, prop in enumerate(fields):
            if not prop:
                continue
            sign = -1 if (joint >= 3 and axis == 0) or (joint == 3 and axis == 2) else 1
            tracks.append(ftrack(prop, [(p[0], sign * p[joint][axis]) for p in poses], "SmoothStep"))

    anchor = s.entity(label, parent, pos, (0, yaw, 0), (height,) * 3)
    pose = dict(LeftArm=arm(elbow=bends[0]), RightArm=arm(elbow=bends[1]))
    if seated:
        pose.update(SeatHeight=.57, LeftLeg=leg(foot=(-.15, 0, .38)), RightLeg=leg(foot=(.17, 0, .45)))
    figure = actor(s, anchor, role, body, atlas, (0, 0, 0), stance="Seated" if seated else "Standing", **pose)
    if beat:
        anchor.add({"Type": "VenueBeat", "Every": beat[0], "Phase": beat[1], "Offset": [0, 0, 0], "SyncSequence": True})
    anchor.add({"Type": "Sequence", "Clip": clip(venue, role, end, tracks), "PlayOnStart": True,
                "Loop": True, "Speed": 0. if beat else speed, "Bindings": [{"Slot": "Body", "Target": figure.guid}]})
    return anchor
