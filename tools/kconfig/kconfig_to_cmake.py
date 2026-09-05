# ============================================================================
# NxtCore Kconfig CMake Generator
# ============================================================================
#
# @file    generate_cmake.py
# @brief   Generate CMake configuration variables from a Kconfig .config.
#
# The generated file contains:
#
#     CONFIG_<SYMBOL>
#
# variables that can be consumed directly by CMake.
#
# Kconfig remains the single source of truth.
#
# ============================================================================

import sys
from pathlib import Path

import kconfiglib


def cmake_value(symbol):
    """
    Convert a Kconfig symbol value into a CMake value.
    """

    value = symbol.str_value

    if symbol.type == kconfiglib.BOOL:
        return "ON" if value == "y" else "OFF"

    if symbol.type == kconfiglib.TRISTATE:
        if value == "y":
            return "ON"
        if value == "m":
            return "ON"
        return "OFF"

    if symbol.type in (
        kconfiglib.INT,
        kconfiglib.HEX,
    ):
        return value

    if symbol.type == kconfiglib.STRING:
        escaped = value.replace("\\", "\\\\").replace('"', '\\"')
        return f'"{escaped}"'

    return value


def generate(kconfig_file, config_file, output_file):
    """
    Load Kconfig and generate a CMake configuration file.
    """

    kconf = kconfiglib.Kconfig(kconfig_file)

    if Path(config_file).exists():
        kconf.load_config(config_file)

    output = []

    output.append("# ============================================================================")
    output.append("# NxtCore Generated Kconfig CMake Configuration")
    output.append("# ============================================================================")
    output.append("#")
    output.append("# DO NOT EDIT.")
    output.append("#")
    output.append("# Generated from Kconfig .config.")
    output.append("#")
    output.append("# ============================================================================")
    output.append("")

    symbols = sorted(
        kconf.unique_defined_syms,
        key=lambda sym: sym.name
    )

    for symbol in symbols:

        if symbol.name is None:
            continue

        value = cmake_value(symbol)

        output.append(
            f"set(CONFIG_{symbol.name} {value})"
        )

    output.append("")

    Path(output_file).parent.mkdir(
        parents=True,
        exist_ok=True
    )

    Path(output_file).write_text(
        "\n".join(output),
        encoding="utf-8"
    )


if __name__ == "__main__":

    if len(sys.argv) != 4:
        print(
            "Usage: generate_cmake.py "
            "<Kconfig> <.config> <output.cmake>"
        )
        sys.exit(1)

    generate(
        sys.argv[1],
        sys.argv[2],
        sys.argv[3]
    )
