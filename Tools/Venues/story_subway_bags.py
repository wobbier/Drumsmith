"""The things people brought to Bellwoods. Model origins are on the floor, +Z forward."""
from story_afterlife_mesh import Mesh
from story_subway_ironwork import export


def scooter():
    m = Mesh('KickScooter')
    # A child's three-wheeler. Twin front wheels keep the bars up without a stand.
    m.box((0, .072, -.045), (.13, .041, .435), 'iris', taper=.94)
    m.box((0, .094, -.035), (.102, .005, .353), 'grille')
    for i in range(3):
        m.box((0, .098, -.14 + i*.05), (.075, .004, .015), 'sky')
    m.tube([(-.10, .062, .228), (.10, .062, .228)], .024, 'chrome', 6)
    for x, z in ((-.102, .228), (.102, .228), (0, -.278)):
        m.lathe((x, .06, z), [(.04, -.018), (.06, -.011), (.06, .011), (.04, .018)], 'rubber', 10, 'x')
        m.lathe((x, .06, z), [(.033, -.02), (.033, .02)], 'gold', 8, 'x')
    m.tube([(0, .07, .12), (0, .095, .215), (0, .38, .18)], [.037, .032, .025], 'iris')
    m.tube([(0, .37, .18), (0, .78, .126)], .016, 'chrome')
    m.tube([(0, .39, .177), (0, .428, .172)], .025, 'gold')
    m.tube([(-.19, .78, .126), (.19, .78, .126)], .015, 'chrome')
    for d in (-1, 1):
        m.tube([(.09*d, .78, .126), (.20*d, .78, .126)], .025, 'iris')
    m.box((0, .122, -.259), (.066, .016, .130), 'iris', (27, 0, 0))
    return m


def lunchbox():
    m = Mesh('FoxLunchbox')
    m.box((0, .145, 0), (.299, .29, .185), 'cab_red', taper=.86)
    m.box((0, .112, .09), (.26, .214, .057), 'cone', taper=.91)
    m.tube([(-.06, .28, 0), (-.043, .33, 0), (.043, .33, 0), (.06, .28, 0)], .014, 'navy', 6)
    for d in (-1, 1):
        m.box((d*.092, .244, .087), (.10, .103, .039), 'cone', (0, 0, -17*d), taper=.12)
        m.box((d*.061, .090, .119), (.132, .07, .017), 'paper', (0, 0, 22*d))
        m.box((d*.068, .15, .121), (.02, .023, .012), 'black')
    m.box((0, .085, .128), (.022, .024, .013), 'black', taper=1.45)
    return m


def tote():
    m = Mesh('NightBag')
    m.box((0, .158, 0), (.33, .316, .153), 'paper', taper=1.08)
    m.box((0, .32, 0), (.36, .024, .17), 'drum_red', taper=.98)
    m.box((0, .335, 0), (.323, .009, .145), 'deck_dark')
    for d in (-1, 1):
        m.tube([(-.096, .29, d*.08), (-.066, .46, d*.022), (0, .48, 0),
                (.066, .46, d*.022), (.096, .29, d*.08)], .009, 'drum_red', 5)
        m.lathe((0, .17, d*.084), [(.079, -.005), (.079, .005)], 'drum_red', 10, 'z')
        m.box((0, .17, d*.092), (.109, .029, .008), 'paper')
    return m


def case():
    m = Mesh('RedCarryOn')
    for d in (-1, 1):
        for z in (-.076, .076):
            m.tube([(.154*d, .038, z), (.184*d, .038, z)], .038, 'rubber')
        m.tube([(.117*d, .60, -.09), (.117*d, .972, -.09)], .013, 'chrome')
    m.tube([(-.131, .967, -.09), (.131, .967, -.09)], .023, 'rubber')
    m.box((0, .35, 0), (.391, .602, .245), 'cab_red', taper=.98)
    m.box((0, .35, .036), (.404, .611, .023), 'cab_dark')
    for i in (-2, -1, 0, 1, 2):
        m.box((i*.066, .35, .126), (.031, .516, .013), 'amb_red')
    m.box((-.065, .51, .143), (.161, .082, .012), 'paper', (0, 0, -12))
    m.box((-.065, .52, .152), (.159, .022, .009), 'iris', (0, 0, -12))
    m.box((.075, .173, .139), (.096, .086, .014), 'gold', (0, 0, 20))
    return m


def cleaner():
    m = Mesh('LastShift')
    m.box((0, .124, 0), (.54, .084, .82), 'steel_dark')
    for d in (-1, 1):
        for z in (-.30, .30):
            m.tube([(.186*d, .054, z), (.236*d, .054, z)], .054, 'rubber')
        m.tube([(.221*d, .15, .316), (.221*d, .884, .316)], .022, 'chrome')
    m.tube([(-.24, .89, .316), (.24, .89, .316)], .025, 'rubber')
    # Open yellow wringer, cleaning solution and a mop on its clip.
    m.lathe((0, .169, -.158), [(.152, 0), (.196, .32), (.209, .33), (.209, .359),
                                (.186, .359), (.173, .247)], 'gold', 10)
    m.lathe((0, .409, -.158), [(.171, .001), (.171, .014)], 'iris', 10)
    m.tube([(0, .42, -.196), (.195, 1.42, -.05)], .016, 'wood')
    m.tube([(.195, 1.42, -.05), (.215, 1.52, -.035)], .026, 'cab_red')
    m.box((0, .392, .164), (.46, .453, .25), 'steel')
    m.box((0, .655, .167), (.478, .082, .29), 'navy')
    for i, ink in enumerate(('paper', 'cone', 'sky')):
        m.lathe((-.133 + i*.129, .697, .151), [(.046, 0), (.046, .13), (.022, .16),
                                             (.021, .19)], ink, 6)
        m.box((-.135 + i*.129, .899, .152), (.04, .027, .095), 'cab_red')
    # Wet floor sign with a stick figure losing its footing.
    for d in (-1, 1):
        m.box((.534, .257, d*.085), (.304, .524, .028), 'gold', (-18*d, 0, 0), taper=.74)
    m.box((.534, .512, 0), (.218, .018, .068), 'gold_dark')
    m.lathe((.47, .357, -.074), [(.026, 0), (.026, .012)], 'rubber', 8, 'z')
    for line in [[(.477, .324), (.542, .223), (.563, .281), (.632, .326)],
                 [(.444, .276), (.49, .307), (.58, .322)], [(.539, .223), (.622, .187)]]:
        m.tube([(x, y, -.191 + .325*y) for x, y in line], .01, 'rubber', 5)
    return m


def workwear():
    m = Mesh('ShiftVest')
    # A fitted tabard with reflective tape across the ribs and waist.
    for base, top, ink in ((.005, .06, 'cone'), (.06, .107, 'paper'), (.107, .263, 'cone'),
                           (.263, .30, 'paper'), (.3, .392, 'cone')):
        m.tube([(0, base, -.007), (0, top, -.007)], .236, ink, 10, squash=.93)
    for d in (-1, 1):
        m.tube([(.126*d, .369, .122), (.146*d, .529, .067),
                (.148*d, .562, -.034), (.14*d, .533, -.135),
                (.125*d, .351, -.145)], .063, 'cone', 6)
        m.box((.115*d, .372, .181), (.026, .098, .014), 'paper')
    m.box((0, .198, .214), (.015, .39, .01), 'rubber')
    return m


def build():
    # The faceted caps close the shoulder seams in the cut crowd pieces.
    # Use one mesh and match its colour to the actor's clothes in the level.
    sleeves = Mesh('Sleeves')
    for side in (-1, 1):
        sleeves.blob((.168*side, .502, -.028), .097, 'white', detail=1, scale=(1, .90, 1.06))
    for mesh in (scooter(), lunchbox(), tote(), case(), cleaner(), workwear(), sleeves):
        export(mesh)
