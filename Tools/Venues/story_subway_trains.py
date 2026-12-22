"""Bellwoods rolling stock. See Art/Venues/StorySubway/Train.blend and export_train.py."""

LOCAL = 'Assets/Venues/StorySubway/Models/'


def carriage(s, parent, z, near):
    """Place two coupled cars. The calling sequence moves the whole train along X."""
    train = s.group('Eastbound' if near else 'Westbound', parent, (0, 0, z))
    for end in (-1, 1):
        front = (end > 0) == near
        car = s.entity('Leading car' if front else 'Trailing car', train,
                       (end * 5.9, 0, 0), (0, 0 if end > 0 else 180, 0))
        s.prop('Bellwoods rapid transit', car, LOCAL + 'TrainCoach.obj', (0, 0, 0))

        def finish(model, rgb, power):
            # One mesh per finish lets both lines share the body and fittings.
            part = {'CastShadows': False, 'Material': {
                'Type': 'StandardMaterial', 'DiffuseColor': rgb, 'Roughness': .55,
                'EmissiveColor': rgb, 'EmissiveIntensity': power}}
            s.entity(model, car).add({'Type': 'Model', 'ModelPath': LOCAL + model + '.obj',
                                      'Compact': True, 'Parts': {f'{model}.obj#0/{model}#0/@#0': part}})

        finish('TrainStripe', (1, .055, .022) if near else (.018, .56, .49), .12)
        finish('TrainInterior', (1, .68, .35) if near else (1, .85, .57), .95)
        finish('TrainHarbour' if near else 'TrainWestway', (1, .43, .06), 2.6)
        finish('TrainLights', (1, .91, .74) if front else (1, .024, .009), 4.0)
    return train
