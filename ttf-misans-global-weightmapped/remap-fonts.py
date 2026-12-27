import argparse
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass
from multiprocessing import get_context
from pathlib import Path
from xml.etree import ElementTree as ET

from fontTools.otlLib.builder import buildStatTable
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont


@dataclass(frozen=True)
class Family:
    stem: str
    name: str
    languages: str = ""
    bold_coordinate: float | None = None

    def source(self, directory: Path) -> Path:
        return directory / f"{self.stem}VF.ttf"

    def face(self, directory: Path, style: str) -> Path:
        return directory / f"{self.stem}-{style}.ttf"


FAMILIES = (
    Family("MiSans", "MiSans"),
    Family("MiSansLatin", "MiSans Latin", "vi"),
    Family("MiSansTC", "MiSans TC", "zh-tw zh-hk zh-mo zh-hant"),
    Family("MiSansJapanese", "MiSans Japanese", "ja"),
    Family("MiSansKorean", "MiSans Korean", "ko", bold_coordinate=470),
    Family("MiSansArabic", "MiSans Arabic UI", "ar fa ur"),
    Family("MiSansBengali", "MiSans Bengali", "bn as"),
    Family("MiSansDevanagari", "MiSans Devanagari", "hi mr ne sa"),
    Family("MiSansGujarati", "MiSans Gujarati", "gu"),
    Family("MiSansGurmukhi", "MiSans Gurmukhi", "pa"),
    Family("MiSansKannada", "MiSans Kannada", "kn"),
    Family("MiSansKhmer", "MiSans Khmer", "km"),
    Family("MiSansLao", "MiSans Lao", "lo"),
    Family("MiSansMalayalam", "MiSans Malayalam", "ml"),
    Family("MiSansMyanmar", "MiSans Myanmar", "my"),
    Family("MiSansOdia", "MiSans Odia", "or"),
    Family("MiSansTamil", "MiSans Tamil", "ta"),
    Family("MiSansTelugu", "MiSans Telugu", "te"),
    Family("MiSansThai", "MiSans Thai", "th"),
    Family("MiSansTibetan", "MiSans Tibetan", "bo dz"),
)

# Original named instance, installed style, and installed OpenType weight.
WEIGHTS = (
    ("Regular", "Light", 300),
    ("Medium", "Regular", 400),
    ("Demibold", "Medium", 500),
    ("Semibold", "Bold", 700),
)
BOLD_FLAG = 1 << 5
REGULAR_FLAG = 1 << 6
STYLE_FLAGS = (1 << 0) | BOLD_FLAG | REGULAR_FLAG | (1 << 9)
CONFIG_NAME = "75-misans-global-weightmapped.conf"


def set_face_metadata(font: TTFont, family: Family, style: str, weight: int, build_id: str) -> None:
    bold = style == "Bold"
    regular = style == "Regular"
    postscript_name = f"{family.stem}-{style}"
    full_name = f"{family.name} {style}"
    names = {
        1: family.name if regular or bold else full_name,
        2: "Bold" if bold else "Regular",
        3: f"{build_id};{postscript_name}",
        4: full_name,
        6: postscript_name,
        16: family.name,
        17: style,
        21: family.name,
        22: style,
    }
    name_table = font["name"]
    replaced_ids = names.keys() | {18, 25}
    name_table.names = [
        record for record in name_table.names if record.nameID not in replaced_ids
    ]
    for name_id, value in names.items():
        name_table.setName(value, name_id, 3, 1, 0x409)
        name_table.setName(value, name_id, 3, 10, 0x409)
        name_table.setName(value, name_id, 1, 0, 0)

    os2 = font["OS/2"]
    os2.usWeightClass = weight
    flags = {"Bold": BOLD_FLAG, "Regular": REGULAR_FLAG}.get(style, 0)
    os2.fsSelection = (os2.fsSelection & ~STYLE_FLAGS) | flags
    os2.panose.bWeight = weight // 100 + 1
    head = font["head"]
    head.macStyle = (head.macStyle & ~0b11) | int(bold)

    buildStatTable(font, [{
        "tag": "wght",
        "name": "Weight",
        "values": [{"value": weight, "name": style}],
    }])
    if "DSIG" in font:
        del font["DSIG"]


def instantiate_family(family: Family, vendor: Path, output: Path, build_id: str) -> str:
    source = family.source(vendor)
    with TTFont(source, lazy=True) as font:
        names = font["name"]
        instances = {
            names.getDebugName(instance.subfamilyNameID).casefold(): instance.coordinates
            for instance in font["fvar"].instances
        }

    coordinates_used = []
    for original, style, weight in WEIGHTS:
        coordinates = instances[original.casefold()]
        source_style = original
        if style == "Bold" and family.bold_coordinate is not None:
            coordinates = {**coordinates, "wght": family.bold_coordinate}
            source_style = "Custom"
        with TTFont(source, recalcTimestamp=False) as font:
            instantiateVariableFont(font, coordinates, inplace=True, static=True)
            set_face_metadata(font, family, style, weight, build_id)
            font.save(family.face(output, style), reorderTables=False)
        coordinates_used.append(f"{source_style} {coordinates['wght']:g} -> {weight}")
    return f"{family.name}: {', '.join(coordinates_used)}"


def fontconfig_rule(root: ET.Element, names: list[str], mode: str, language: str = "") -> None:
    rule = ET.SubElement(root, "match", target="pattern")
    test = ET.SubElement(rule, "test", qual="any", name="family")
    ET.SubElement(test, "string").text = "MiSans"
    if language:
        test = ET.SubElement(rule, "test", name="lang", compare="contains")
        ET.SubElement(test, "string").text = language
    edit = ET.SubElement(rule, "edit", name="family", mode=mode, binding="same")
    for name in names:
        ET.SubElement(edit, "string").text = name


def write_fontconfig(path: Path) -> None:
    root = ET.Element("fontconfig")
    ET.SubElement(root, "description").text = "Choose MiSans Global faces for the requested language"
    for family in FAMILIES:
        for language in family.languages.split():
            fontconfig_rule(root, [family.name], "prepend", language)
    fallback = [family.name for family in FAMILIES if family.name != "MiSans"]
    fontconfig_rule(root, [*fallback, "MiSans L3"], "append")
    ET.indent(root, space="  ")
    header = '<?xml version="1.0"?>\n<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">\n'
    path.write_text(header + ET.tostring(root, encoding="unicode") + "\n", encoding="utf-8")


def verify(vendor: Path, output: Path) -> None:
    expected = {family.face(output, style) for family in FAMILIES for _, style, _ in WEIGHTS}
    if set(output.glob("*.ttf")) != expected:
        raise ValueError("Unexpected set of generated TTF faces")
    for family in FAMILIES:
        with TTFont(family.source(vendor), lazy=True) as original:
            cmap = original.getBestCmap()
            layout = {table for table in ("GSUB", "GPOS") if table in original}
            variation_sequences = {
                selector: entries
                for table in original["cmap"].tables if table.format == 14
                for selector, entries in table.uvsDict.items()
            }
        for _, style, weight in WEIGHTS:
            path = family.face(output, style)
            with TTFont(path, lazy=True) as font:
                names = font["name"]
                if (names.getBestFamilyName(), names.getBestSubFamilyName()) != (family.name, style):
                    raise ValueError(f"{path.name}: unexpected font names")
                if "fvar" in font or "gvar" in font or font["OS/2"].usWeightClass != weight:
                    raise ValueError(f"{path.name}: expected a static font with weight {weight}")
                if style == "Regular" and (
                    names.getDebugName(1) != family.name
                    or names.getDebugName(2) != "Regular"
                    or (font["OS/2"].fsSelection & STYLE_FLAGS) != REGULAR_FLAG
                ):
                    raise ValueError(f"{path.name}: expected the family's Regular face")
                if font.getBestCmap() != cmap or any(table not in font for table in layout):
                    raise ValueError(f"{path.name}: lost character mappings or shaping tables")
                actual_sequences = {
                    selector: entries
                    for table in font["cmap"].tables if table.format == 14
                    for selector, entries in table.uvsDict.items()
                }
                if actual_sequences != variation_sequences:
                    raise ValueError(f"{path.name}: lost Unicode variation sequences")
    with TTFont(vendor / "MiSansL3.otf", lazy=True) as l3:
        if l3["name"].getBestFamilyName() != "MiSans L3" or "fvar" in l3:
            raise ValueError("Expected the vendor's static MiSans L3 font")
    print(f"Verified {len(expected)} static faces and MiSans L3")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("command", choices=("build", "verify"))
    parser.add_argument("vendor", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("build_id")
    args = parser.parse_args()
    if args.command == "verify":
        verify(args.vendor, args.output)
        return

    args.output.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(max_workers=4, mp_context=get_context("fork")) as workers:
        pending = [
            workers.submit(instantiate_family, family, args.vendor, args.output, args.build_id)
            for family in FAMILIES
        ]
        for task in pending:
            print(task.result(), flush=True)
    write_fontconfig(args.output / CONFIG_NAME)


if __name__ == "__main__":
    main()
