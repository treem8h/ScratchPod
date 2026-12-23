import argparse
import json
import shutil
from pathlib import Path

ORDER = [
    ("B", 1, 4, 16, 30),
    ("B", 2, 4, 17, 34),
    ("A", 3, 4, 18, 38),
    ("B", 3, 5, 19, 40),
    ("A", 5, 5, 20, 44),
    ("B", 6, 5, 21, 40),
    ("B", 7, 5, 22, 40),
    ("A", 8, 6, 23, 32),
    ("B", 11, 6, 23, 32),
    ("A", 10, 6, 24, 34),
    ("A", 12, 7, 25, 36),
    ("B", 12, 7, 26, 32),
]
SPRITES = ["disc_*.png", "discs/disc_*_?.png", "discs/mini_*.png", "power_*.png", "hole.png",
           "platter.png", "drain/entry_hole.png", "ui/hud_bar.png", "backgrounds/title.png"]


def main():
    parser = argparse.ArgumentParser(description="Assemble the final Groove Chain level pack")
    parser.add_argument("--assets", type=Path, required=True, help="game-assets folder with levels-A and levels-B")
    parser.add_argument("--output", type=Path, required=True, help="folder to write (levels.json + png/)")
    args = parser.parse_args()
    packs = {key: json.loads((args.assets / f"levels-{key}" / "levels.json").read_text())["levels"]
             for key in "AB"}
    png = args.output / "png"
    png.mkdir(parents=True, exist_ok=True)
    levels = []
    for index, (pack, number, colors, speed, discs) in enumerate(ORDER):
        source = packs[pack][number - 1]
        background = (args.assets / "levels-A" / "png" / f"bg_{number - 1:02d}.png" if pack == "A"
                      else args.assets / "levels-B" / "png" / f"bgB_{number - 1:02d}.png")
        shutil.copyfile(background, png / f"bg_{index:02d}.png")
        levels.append({
            "id": index + 1,
            "name": source["name"],
            "source": f"{pack}{number:02d}",
            "shooter": source["shooter"],
            "paths": [{"points": p["points"] if isinstance(p, dict) else p} for p in source["paths"]],
            "colors": colors,
            "discs": discs,
            "speed": speed,
            "rush_speed": source.get("rush_speed", 100),
            "baked": False,
        })
    for pattern in SPRITES:
        for path in sorted((args.assets / "png").glob(pattern)):
            target = png / path.relative_to(args.assets / "png")
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)
    (args.output / "levels.json").write_text(json.dumps({"format": "groove-chain-levels/1", "levels": levels},
                                                        indent=1))
    for level in levels:
        print(f"{level['id']:2} {level['source']} {level['name']:<14} colours {level['colors']} "
              f"speed {level['speed']} discs {level['discs']} x {len(level['paths'])}")


if __name__ == "__main__":
    main()
