#!/usr/bin/env python3
"""Build src/area_data.cpp from the community area/zone tables.

Inputs (see tools/README-data.md):
  areas.tsv : hash, name, schedule_index, schedule_hash, world_x, world_y, zone_area_km2, zone_is_specific
  zones.tsv : schedule_index, schedule_hash, source_file, node, centroid_x, centroid_y, area_km2, base_z, height, polygon

Every area is one named place; every zone is one polygon that groups a set of
areas (the places inside it).  The mod tests the player's position against the
polygons and then picks the closest named area of the zone it is in.

The display names are made here, once, so the mod only carries ready strings.
"""
import csv
import math
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(os.path.dirname(os.path.dirname(HERE)), "ref", "hashdb", "data")

# Basic words the internal place names are built from.  Split greedily,
# longest first, so "northwatsonbay" becomes north + watson + bay.
WORDS = """
airfield airplane airport airstation allapattah ambrosia apple attaway
balsero bay beach belpoint belville bel bobcat bonanza boone bottoms bounty
brown buckskin building capri canyon carjacking casino catalan cathedral
center central city civic county course creek crosstown crude cuba dalton
dale decor district dominator donnie downtown draper east elwood emerald
estate excelsior featherstone flamingo floor freeway frogs galaxymall gator
gellhorn gloria gold goldmine golf goose grassrivers grayson green gulf
hail hamlet harbor hardini hcc heist highway hog hotskidz hyde island jules
kalaga kelly kento key keys la laperle leaflinks leonard leonida leonidastate
links little lummox mall manifest mariana maroon marsh mears memorial mile
millport minimall moreau morales mount murica north ocean orchard panos
park peacock pelican permit pine pink plaza point port powr prison raceway
redapple refreshments research retreat ridge riquezas river rock rockridge
route rushwood sabal saint salton sandbar sandbars sans sarasota sharktooth
shadygrove shoeless shopping shorelinemarket south springs starfish state
steel stockyard street sun supply tequesta the thesteel tishawocka town
trail treats tyrone vcia vc venture vespucci vice vicecity vines vinewood
vol washington watson waxman way west wild willard wind winwood yrelax spa
zephyris
""".split()

WORD_SET = sorted(set(WORDS), key=len, reverse=True)


def split_words(text):
    out = []
    low = text.lower()
    i = 0
    while i < len(low):
        for w in WORD_SET:
            if low.startswith(w, i):
                out.append(w)
                i += len(w)
                break
        else:
            j = i + 1
            while j < len(low) and not any(low.startswith(w, j) for w in WORD_SET):
                j += 1
            out.append(low[i:j])
            i = j
    return out


# Names that must read exactly like this, whatever the splitter does.
OVERRIDES = {
    "region_vicecity": "Vice City",
    "region_vice_beach": "Vice Beach",
    "region_vicedale_county": "Vice Dale County",
    "region_westvicedalecounty": "West Vice Dale County",
    "region_southvicedalecounty": "South Vice Dale County",
    "region_washingtonbeach": "Washington Beach",
    "region_oceanbeach": "Ocean Beach",
    "region_littlecuba": "Little Cuba",
    "region_littlehardinisland": "Little Hardini Island",
    "region_leonida": "Leonida",
    "region_leonard_county": "Leonard County",
    "region_northleonardcounty": "North Leonard County",
    "region_southleonardcounty": "South Leonard County",
    "region_northmarianacounty": "North Mariana County",
    "region_mariana_county": "Mariana County",
    "region_kelly_county": "Kelly County",
    "region_northkellycounty": "North Kelly County",
    "region_southkellycounty": "South Kelly County",
    "region_lummox_county": "Lummox County",
    "region_eastlummoxcounty": "East Lummox County",
    "region_southwestlummoxcounty": "South West Lummox County",
    "region_northwatsonbay": "North Watson Bay",
    "region_northfrogswater": "North Frogs Water",
    "region_frogswater": "Frogs Water",
    "region_mounthailescountryclub": "Mount Hailes Country Club",
    "mounthailescountryclub": "Mount Hailes Country Club",
    "region_buckskinswamp": "Buckskin Swamp",
    "region_westbuckskinswamp": "West Buckskin Swamp",
    "region_eastbuckskinswamp": "East Buckskin Swamp",
    "leonidastateprison": "Leonida State Prison",
    "region_northkalaga": "North Kalaga",
    "region_southkalaga": "South Kalaga",
    "region_westkalaga": "West Kalaga",
    "region_northmoreau": "North Moreau",
    "region_westmoreau": "West Moreau",
    "region_moreau": "Moreau",
    "region_saintattawayislands": "Saint Attaway Islands",
    "region_milezeroairstation": "Mile Zero Air Station",
    "region_peacockestates": "Peacock Estates",
    "region_peacockbay": "Peacock Bay",
    "region_vcia": "VCIA",
    "region_portvc": "Port VC",
    "region_portgellhorn": "Port Gellhorn",
    "region_gellhorn": "Gellhorn",
    "region_waningsands": "Waning Sands",
    "region_waningsandscentral": "Waning Sands Central",
    "region_grassrivers": "Grassrivers",
    "region_wildhogpoint": "Wild Hog Point",
    "region_wildhogairfield": "Wild Hog Airfield",
    "region_rushwoodlogging": "Rushwood Logging",
    "region_millportharbor": "Millport Harbor",
    "region_millport": "Millport",
    "region_redappleorchard": "Red Apple Orchard",
    "region_gatorplaza": "Gator Plaza",
    "region_catalankey": "Catalan Key",
    "region_northkeylento": "North Key Lento",
    "region_keylento": "Key Lento",
    "region_corsairkey": "Corsair Key",
    "region_maroonkey": "Maroon Key",
    "region_abismokey": "Abismo Key",
    "region_glorianakey": "Gloriana Key",
    "region_riquezaskeys": "Riquezas Keys",
    "region_shoelesskeys": "Shoeless Keys",
    "region_permitkeys": "Permit Keys",
    "region_zephyrislands": "Zephyris Islands",
    "region_framptonislands": "Frampton Islands",
    "region_featherstoneislands": "Featherstone Islands",
    "region_tequestaretreat": "Tequesta Retreat",
    "region_manifestcanyon": "Manifest Canyon",
    "region_rockridge": "Rock Ridge",
    "region_starfishisland": "Starfish Island",
    "region_draperisland": "Draper Island",
    "region_belville": "Belville",
    "region_belvilleeast": "Belville East",
    "region_belvillenorth": "Belville North",
    "region_belvilletown": "Belville Town",
    "region_sandbars": "Sandbars",
    "region_stockyard": "Stockyard",
    "region_laperle": "La Perle",
    "region_downtown": "Downtown",
    "downtown_southwest_zone": "Downtown South West",
    "region_decordistrict": "Deco District",
    "region_southside": "Southside",
    "region_crosstown": "Crosstown",
    "region_bayside": "Bayside",
    "region_belpoint": "Belpoint",
    "region_waxmanisland": "Waxman Island",
    "region_emeraldsprings": "Emerald Springs",
    "region_eastpelicanvalley": "East Pelican Valley",
    "region_southpelicanvalley": "South Pelican Valley",
    "region_ambrosia": "Ambrosia",
    "region_southambrosia": "South Ambrosia",
    "region_ambrosiaeast": "Ambrosia East",
    "region_northbobcatkey": "North Bobcat Key",
    "region_bobcatkey": "Bobcat Key",
    "region_eastbigpine": "East Big Pine",
    "region_northgellhorn": "North Gellhorn",
    "region_southwind": "South Wind",
    "region_leaflinks": "Leaflinks",
    "region_crudeislands": "Crude Islands",
    "region_saint": "Saint",
    "region_bonanza": "Bonanza",
    "region_bar": "Bar",
    "region_eastwatsonbay": "East Watson Bay",
    "region_watsonbay": "Watson Bay",
    "region_vinewoodbeach": "Vinewood Beach",
    "region_waningsands": "Waning Sands",
    "region_hamlet": "Hamlet",
    "region_southwind": "South Wind",
    "region_starfishisland": "Starfish Island",
    "region_moreau": "Moreau",
    "region_sabal": "Sabal",
    "region_tequesta": "Tequesta",
    "region_grayson": "Grayson",
    "region_balsero": "Balsero",
    "region_glorianakey": "Gloriana Key",
    "region_millportharbor": "Millport Harbor",
    "region_belvilleeast": "Belville East",
    "city_01": "Vice City",
    "city_02": "Vice City",
    "city_03": "Vice City",
    "city_04": "Vice City",
    "city_supply": "City Supply",
    "floor7": "Floor 7",
    "gellhorn": "Gellhorn",
    "shadygrovemall": "Shady Grove Mall",
    "galaxymall": "Galaxy Mall",
    "evergreenmall": "Evergreen Mall",
    "crossroadparkminimall": "Crossroad Park Mini Mall",
    "creativemarket": "Creative Market",
    "wilardcenter": "Willard Center",
    "willardcenter": "Willard Center",
    "suninternationalmall": "Sun International Mall",
    "vicegardensshoppingplaza": "Vice Gardens Shopping Plaza",
    "viceciviccenter": "Vice Civic Center",
    "casanovaisland": "Casanova Island",
    "saltonmemorialisland": "Salton Memorial Island",
    "washingtonisland": "Washington Island",
    "atlanticisland": "Atlantic Island",
    "flamingoisland": "Flamingo Island",
    "vespucciisland": "Vespucci Island",
    "boonespeedway": "Boone Speedway",
    "ambrosiaraceway": "Ambrosia Raceway",
    "hotskidzgokarting": "Hot Skidz Go-Karting",
    "panosplaza": "Panos Plaza",
    "decorplaza": "Decor Plaza",
    "excelsiorplaza": "Excelsior Plaza",
    "orchard": "Orchard",
    "marsh": "Marsh",
    "prison": "Prison",
    "casino": "Casino",
    "golf": "Golf Course",
    "baseball": "Baseball Field",
    "airport": "Airport",
    "airstation": "Air Station",
    "construction": "Construction Site",
    "hamlet": "Hamlet",
    "rustytown": "Rusty Town",
    "oldbyisland": "Oldby Island",
    "hamletshoppingplaza": "Hamlet Shopping Plaza",
    "shorelinemarket": "Shoreline Market",
    "riminimall": "Rimini Mall",
    "bountyplazamall": "Bounty Plaza Mall",
    "moralesminimall": "Morales Mini Mall",
    "julesshoppingcenter": "Jules Shopping Center",
    "shoppingplaza": "Shopping Plaza",
    "elwoodlewisvillagemall": "Elwood Lewis Village Mall",
    "belvillestripmall": "Belville Strip Mall",
    "yrelaxspa": "Y Relax Spa",
    "tishawocka": "Tishawocka",
    "tyrone": "Tyrone",
    "orange_route": "Orange Route",
    "pink_route": "Pink Route",
    "white_route": "White Route",
    "black_route": "Black Route",
    "green_route": "Green Route",
    "brown_route": "Brown Route",
    "blue_route": "Blue Route",
    "keys_route": "Keys Route",
    "region_leonida": "Leonida",
    "region_westbuckskinswamp": "West Buckskin Swamp",
    "region_northkellycounty": "North Kelly County",
    "region_saintattawayislands": "Saint Attaway Islands",
    "region_southwestlummoxcounty": "South West Lummox County",
    "region_frogswater": "Frogs Water",
    "region_northwatsonbay": "North Watson Bay",
    "region_vicecity": "Vice City",
    "powrbtms": "",
    "research_vol": "",
    "freeway_10": "",
    "freeway_11": "",
}

# Volumes that belong to an activity or a mission, not to a place on the map.
SKIP_DISPLAY = re.compile(r"^(area_.*|.*_\d+|freeway_\d+|region_refreshments_\d+|curiositiesscanned_\d+)$")


def display_name(internal):
    if internal in OVERRIDES:
        return OVERRIDES[internal]
    if SKIP_DISPLAY.match(internal):
        return ""
    base = internal
    for p in ("region_", "city_", "area_", "part_"):
        if base.startswith(p):
            base = base[len(p):]
            break
    words = []
    for chunk in re.split(r"[^A-Za-z0-9]+", base):
        words += split_words(chunk)
    out = []
    for w in words:
        if not w:
            continue
        out.append(w.upper() if w in ("vc", "vcia") else w[:1].upper() + w[1:])
    return " ".join(out)


def main():
    areas = list(csv.DictReader(open(os.path.join(DATA, "traffic", "areas.tsv"), encoding="utf-8"), delimiter="\t"))
    zones = list(csv.DictReader(open(os.path.join(DATA, "traffic", "zones.tsv"), encoding="utf-8"), delimiter="\t"))

    zones_by_key = {}
    for z in zones:
        zones_by_key.setdefault((z["schedule_index"], z["schedule_hash"]), []).append(z)
    areas_by_key = {}
    for a in areas:
        areas_by_key.setdefault((a["schedule_index"], a["schedule_hash"]), []).append(a)

    lines = []
    w = lines.append
    w("// Generated by tools/gen_area_data.py from the community area/zone tables.")
    w("// Do not edit by hand; re-run the generator instead.")
    w('#include "area.h"')
    w("namespace areadata {")

    area_defs = []
    flat_areas = []
    area_symbol = {}
    for a in areas:
        area_symbol[a["name"]] = "A_" + re.sub(r"[^A-Za-z0-9_]", "_", a["name"])

    for a in areas:
        disp = display_name(a["name"])
        radius = math.sqrt(float(a["zone_area_km2"]) / math.pi) * 1000.0
        x = float(a["world_x"])
        y = float(a["world_y"])
        area_defs.append((area_symbol[a["name"]], disp, x, y, radius))
        if disp:
            flat_areas.append((disp, x, y, radius))

    zone_rows = []
    for (idx, h), zs in zones_by_key.items():
        names = [a for a in areas_by_key.get((idx, h), []) if display_name(a["name"])]
        if not names:
            continue
        syms = [area_symbol[a["name"]] for a in names]
        for zi, z in enumerate(zs):
            pts = [p.split(",") for p in z["polygon"].split()]
            pts = [(float(p[0]), float(p[1])) for p in pts if len(p) == 2]
            if len(pts) < 3:
                continue
            arr = "Z_%s_%d" % (re.sub(r"[^A-Za-z0-9_]", "_", idx + "_" + h), zi)
            w("static const float %s[] = {" % arr)
            for k in range(0, len(pts), 8):
                w("    " + ", ".join("%.1ff, %.1ff" % (x, y) for x, y in pts[k:k + 8]) + ",")
            w("};")
            zone_rows.append((arr, len(pts), syms, float(z["area_km2"])))

    w("")
    for sym, disp, x, y, r in area_defs:
        w('static const Area %s = {"%s", %.1ff, %.1ff, %.1ff};' % (sym, disp.replace('"', '\\"'), x, y, r))
    w("")
    for arr, n, syms, km2 in zone_rows:
        w("static const Area* const K_%s[] = {%s};" % (arr, ", ".join("&" + s for s in syms)))
    w("")
    w("const Zone kZones[] = {")
    for arr, n, syms, km2 in zone_rows:
        w("    {%s, %d, K_%s, %d, %.3ff}," % (arr, n, arr, len(syms), km2))
    w("};")
    w("const int kZoneCount = %d;" % len(zone_rows))
    w("")
    w("const Area kAll[] = {")
    for disp, x, y, r in flat_areas:
        w('    {"%s", %.1ff, %.1ff, %.1ff},' % (disp.replace('"', '\\"'), x, y, r))
    w("};")
    w("const int kAllCount = %d;" % len(flat_areas))
    w("}  // namespace areadata")

    out = os.path.join(ROOT, "src", "area_data.cpp")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote", out, "areas", len(flat_areas), "zones", len(zone_rows))
    print("names:", len({d for d, _, _, _ in flat_areas}))


if __name__ == "__main__":
    main()
