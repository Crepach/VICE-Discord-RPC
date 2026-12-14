"""Generate the compact model-to-display-name table from VISE's MIT catalog."""

import json
from pathlib import Path
import re
import sys

catalog = Path(sys.argv[1]).read_text(encoding="utf-8").split("kVehicleCatalog = {{", 1)[1]
catalog = catalog.split("}};", 1)[0]
vehicle_rows = re.findall(
    r'\{"[^"]+", "([^"]+)", "veh_cat_(\w+)", (0x[0-9A-Fa-f]+)ULL, (?:true|false)\}', catalog
)
specific = {
    "motorcycles": "Motorcycle", "bicycles": "Bicycle", "boats": "Watercraft",
    "helicopters": "Helicopter", "planes": "Airplane", "trains": "Train",
}
road = {"super", "sports", "sports_classics", "muscle", "coupes", "sedans",
        "compacts", "suvs", "offroad", "pickups", "vans"}
rows = [
    (int(model, 16), name, specific.get(category, "Car" if category in road else "Other"))
    for name, category, model in vehicle_rows
]
if len(rows) != len({model for model, _, _ in rows}) or len(rows) != 329:
    raise SystemExit("Unexpected VISE vehicle catalog. Expected 329 unique model hashes.")

lines = [
    "// Vehicle names and model hashes from VISE v0.5.2 (MIT).",
    "// See tools/make_vehicle_catalog.py and licenses/VISE.txt.",
    "inline constexpr VehicleEntry vehicles[] = {",
]
for model, name, category in sorted(rows):
    lines.append(f"    {{0x{model:016X}ULL, {json.dumps(name, ensure_ascii=False)}, VehicleKind::{category}}},")
lines.append("};")
Path(sys.argv[2]).write_text("\n".join(lines) + "\n", encoding="utf-8")
