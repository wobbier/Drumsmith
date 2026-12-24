# Steel Mill Tour import notes

The campaign exports the five guest trios and the two possible visiting bassists. The scene uses ordinary story flags for both cameos. No custom venue code is required to show them.

The generator removes stale cooked textures when redrawing the venue paint and invalidates the copied crowd meshes when their material bindings change. When importing an older checkout that has already been cooked, regenerate the venue before recooking the campaign. The generator leaves the shared town atlases alone.
