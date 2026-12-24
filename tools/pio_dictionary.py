"""PlatformIO: let `pio run -t upload` write the dictionary as well.

Runs by itself when the library is used (library.json). If the partition table
has a data partition named "dict", the dictionary chosen in platformio.ini goes
there together with the firmware:

    custom_kana_dictionary = 135k    ; 44k-tiny, 44k, 135k, 228k, a .krd file, none
"""
import inspect
import pathlib
import sys

DEFAULT = "135k"
UNITS = {"K": 1024, "M": 1024 * 1024}


def number(text):
    text = text.strip()
    if text[-1:].upper() in UNITS:
        return int(text[:-1], 0) * UNITS[text[-1].upper()]
    return int(text, 0)


def find_partition(csv, name="dict"):
    """Offset and size of a partition; offsets left empty follow the previous one."""
    end = 0x9000
    for line in csv.splitlines():
        cells = [c.strip() for c in line.split("#")[0].split(",")]
        if len(cells) < 5:
            continue
        align = 0x10000 if cells[1] in ("app", "0") else 0x1000
        offset = number(cells[3]) if cells[3] else (end + align - 1) // align * align
        size = number(cells[4])
        if cells[0] == name:
            return offset, size
        end = offset + size
    return None


def locate(choice, library, project):
    if (library / "dictionaries" / f"kana-{choice}.krd").is_file():
        return library / "dictionaries" / f"kana-{choice}.krd"
    return project / choice


def plan(csv, choice, library, project):
    """(offset, file) to flash, or None. Raises ValueError with advice."""
    if choice == "none":
        return None
    partition = find_partition(csv)
    if not partition:
        return None
    offset, size = partition
    path = locate(choice, library, project)
    if not path.is_file():
        raise ValueError(f"custom_kana_dictionary = {choice}: no such dictionary")
    if path.stat().st_size > size:
        raise ValueError(f"{path.name} ({path.stat().st_size} bytes) does not fit the dict "
                         f"partition ({size} bytes); choose a smaller one or enlarge it")
    return offset, path


def main(env):
    if env.get("PIOPLATFORM") != "espressif32":
        return
    table = pathlib.Path(env.subst("$PARTITIONS_TABLE_CSV") or "")
    if not table.is_file():
        return
    # SCons does not define __file__.
    library = pathlib.Path(inspect.currentframe().f_code.co_filename).resolve().parents[1]
    choice = env.GetProjectOption("custom_kana_dictionary", DEFAULT).strip()
    try:
        image = plan(table.read_text(encoding="utf-8"), choice, library,
                     pathlib.Path(env.subst("$PROJECT_DIR")))
    except ValueError as e:
        sys.stderr.write(f"Kana-C Mini: {e}\n")
        env.Exit(1)
        return
    if image:
        print(f"Kana-C Mini: upload includes {image[1].name} at {image[0]:#x}")
        env.Append(FLASH_EXTRA_IMAGES=[(hex(image[0]), str(image[1]))])


if "Import" in globals():
    Import("env")  # noqa: F821
    main(DefaultEnvironment())  # noqa: F821
