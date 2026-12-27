import argparse
from pathlib import Path

from fontTools.ttLib import TTFont


FAMILY = "Maple Mono NF"
STEM = "MapleMono-NF"
WEIGHTS = (
    ("Medium", "Light", 300),
    ("SemiBold", "Medium", 500),
    ("Bold", "Bold", 700),
)
STYLE_FLAGS = (1 << 0) | (1 << 5) | (1 << 6) | (1 << 9)
BOLD_FLAG = 1 << 5


def remap(source: Path, destination: Path, style: str, weight: int, build_id: str) -> None:
    bold = style == "Bold"
    fullname = f"{FAMILY} {style}"
    postscript_name = f"{STEM}-{style}"
    names = {
        1: FAMILY if bold else fullname,
        2: "Bold" if bold else "Regular",
        3: f"{build_id};{postscript_name}",
        4: fullname,
        6: postscript_name,
        16: FAMILY,
        17: style,
        21: FAMILY,
        22: style,
    }
    with TTFont(source, recalcTimestamp=False) as font:
        table = font["name"]
        table.names = [record for record in table.names if record.nameID not in names]
        for name_id, value in names.items():
            table.setName(value, name_id, 3, 1, 0x409)
            table.setName(value, name_id, 3, 10, 0x409)
            table.setName(value, name_id, 1, 0, 0)

        os2 = font["OS/2"]
        os2.usWeightClass = weight
        os2.fsSelection = (os2.fsSelection & ~STYLE_FLAGS) | (BOLD_FLAG if bold else 0)
        os2.panose.bWeight = weight // 100 + 1
        head = font["head"]
        head.macStyle = (head.macStyle & ~0b11) | int(bold)
        if "DSIG" in font:
            del font["DSIG"]
        font.save(destination, reorderTables=False)


def verify(source: Path, destination: Path, weight: int) -> None:
    with TTFont(source, lazy=True) as original, TTFont(destination, lazy=True) as font:
        if font["name"].getBestFamilyName() != FAMILY or font["OS/2"].usWeightClass != weight:
            raise ValueError(f"{destination.name}: unexpected font name or weight")
        if font.getBestCmap() != original.getBestCmap():
            raise ValueError(f"{destination.name}: changed Unicode mapping")
        for table in ("glyf", "hmtx"):
            if font.getTableData(table) != original.getTableData(table):
                raise ValueError(f"{destination.name}: changed {table}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("build_id")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)

    for original, style, weight in WEIGHTS:
        source = args.source / f"{STEM}-{original}.ttf"
        destination = args.output / f"{STEM}-{style}.ttf"
        remap(source, destination, style, weight, args.build_id)
        verify(source, destination, weight)
        print(f"{FAMILY}: {original} -> {weight}")


if __name__ == "__main__":
    main()
