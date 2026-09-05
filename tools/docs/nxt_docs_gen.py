#!/usr/bin/env python3
# ============================================================================
# NxtDoc
# ============================================================================
#
# @file    main.py
# @brief   NxtCore documentation generator.
#
# NxtDoc combines:
#
#   - NxtCore Kconfig
#   - NxtCore .config
#   - Doxygen XML
#
# and generates the NxtCore project documentation.
#
# Pipeline:
#
#   C/C++ source
#       |
#       v
#   Doxygen
#       |
#       v
#   Doxygen XML
#       |
#       +-------------------+
#       |                   |
#       v                   v
#   API documentation    Kconfig
#       |                   |
#       +---------+---------+
#                 |
#                 v
#             NxtDoc
#                 |
#                 v
#          Generated Markdown
#
# ============================================================================

from __future__ import annotations

import argparse
import sys
import xml.etree.ElementTree as ET

from dataclasses import dataclass
from pathlib import Path
from typing import Iterable


# ============================================================================
# Version
# ============================================================================

NXTDOC_VERSION = "0.1.0"


# ============================================================================
# Data Models
# ============================================================================

@dataclass
class DoxygenFile:
    """Representation of a Doxygen documented source/header file."""

    name: str
    path: str
    brief: str = ""
    description: str = ""


@dataclass
class DoxygenClass:
    """Representation of a Doxygen documented class/struct."""

    name: str
    kind: str
    brief: str = ""
    description: str = ""


@dataclass
class KconfigSymbol:
    """Representation of a Kconfig symbol."""

    name: str
    type: str = ""
    prompt: str = ""
    help_text: str = ""
    value: str = ""


# ============================================================================
# Logging
# ============================================================================

def log_info(message: str) -> None:
    print(f"[NxtDoc] {message}")


def log_warning(message: str) -> None:
    print(f"[NxtDoc] WARNING: {message}")


def log_error(message: str) -> None:
    print(f"[NxtDoc] ERROR: {message}", file=sys.stderr)


# ============================================================================
# Argument Parsing
# ============================================================================

def create_argument_parser() -> argparse.ArgumentParser:
    """Create the NxtDoc command-line argument parser."""

    parser = argparse.ArgumentParser(
        prog="nxtdoc",
        description="NxtCore-SRT documentation generator.",
    )

    parser.add_argument(
        "--kconfig",
        required=True,
        type=Path,
        help="Path to the root Kconfig file.",
    )

    parser.add_argument(
        "--config",
        required=True,
        type=Path,
        help="Path to the generated .config file.",
    )

    parser.add_argument(
        "--doxygen",
        required=True,
        type=Path,
        help="Path to the Doxygen XML directory.",
    )

    parser.add_argument(
        "--output",
        required=True,
        type=Path,
        help="Output directory for generated documentation.",
    )

    parser.add_argument(
        "--version",
        required=True,
        help="NxtCore project version.",
    )

    parser.add_argument(
        "--verbose",
        action="store_true",
        help="Enable verbose output.",
    )

    parser.add_argument(
        "--nxtdoc-version",
        action="version",
        version=NXTDOC_VERSION,
    )

    return parser


# ============================================================================
# Validation
# ============================================================================

def validate_inputs(args: argparse.Namespace) -> None:
    """Validate all input paths."""

    if not args.kconfig.exists():
        raise FileNotFoundError(
            f"Kconfig root not found: {args.kconfig}"
        )

    if not args.config.exists():
        raise FileNotFoundError(
            f"Kconfig configuration not found: {args.config}"
        )

    if not args.doxygen.exists():
        raise FileNotFoundError(
            f"Doxygen XML directory not found: {args.doxygen}"
        )

    index_file = args.doxygen / "index.xml"

    if not index_file.exists():
        raise FileNotFoundError(
            f"Doxygen XML index not found: {index_file}"
        )

    args.output.mkdir(
        parents=True,
        exist_ok=True,
    )


# ============================================================================
# Text Utilities
# ============================================================================

def clean_text(text: str | None) -> str:
    """Normalize whitespace in documentation text."""

    if not text:
        return ""

    return " ".join(text.split())


def xml_text(element: ET.Element | None) -> str:
    """Extract normalized text from an XML element."""

    if element is None:
        return ""

    return clean_text(
        "".join(
            element.itertext()
        )
    )


def safe_filename(name: str) -> str:
    """Convert a name into a filesystem-safe filename."""

    result = []

    for character in name:
        if character.isalnum() or character in ("_", "-", "."):
            result.append(character)
        else:
            result.append("_")

    return "".join(result)


# ============================================================================
# Doxygen Parser
# ============================================================================

class DoxygenParser:
    """Parser for Doxygen XML output."""

    def __init__(
        self,
        xml_directory: Path,
    ) -> None:

        self.xml_directory = xml_directory

    # ------------------------------------------------------------------------
    # Parse
    # ------------------------------------------------------------------------

    def parse(
        self,
    ) -> tuple[list[DoxygenFile], list[DoxygenClass]]:

        files: list[DoxygenFile] = []
        classes: list[DoxygenClass] = []

        index_path = self.xml_directory / "index.xml"

        log_info(
            f"Reading Doxygen index: {index_path}"
        )

        root = ET.parse(index_path).getroot()

        compounds = root.findall(
            ".//compound"
        )

        for compound in compounds:

            kind = compound.get(
                "kind",
                "",
            )

            refid = compound.get(
                "refid",
                "",
            )

            name_element = compound.find(
                "name"
            )

            name = xml_text(
                name_element
            )

            if not name:
                continue

            if kind == "file":

                data = self._parse_file(
                    refid
                )

                if data is not None:
                    files.append(data)

            elif kind in (
                "class",
                "struct",
                "union",
            ):

                data = self._parse_class(
                    refid,
                    kind,
                )

                if data is not None:
                    classes.append(data)

        return files, classes

    # ------------------------------------------------------------------------
    # File
    # ------------------------------------------------------------------------

    def _parse_file(
        self,
        refid: str,
    ) -> DoxygenFile | None:

        if not refid:
            return None

        xml_path = (
            self.xml_directory
            / f"{refid}.xml"
        )

        if not xml_path.exists():
            log_warning(
                f"Missing Doxygen file: {xml_path}"
            )
            return None

        root = ET.parse(
            xml_path
        ).getroot()

        compound = root.find(
            ".//compounddef"
        )

        if compound is None:
            return None

        name = xml_text(
            compound.find("compoundname")
        )

        location = compound.find(
            "location"
        )

        path = ""

        if location is not None:
            path = location.get(
                "file",
                "",
            )

        brief = xml_text(
            compound.find("briefdescription")
        )

        description = xml_text(
            compound.find("detaileddescription")
        )

        return DoxygenFile(
            name=name,
            path=path,
            brief=brief,
            description=description,
        )

    # ------------------------------------------------------------------------
    # Class / Struct
    # ------------------------------------------------------------------------

    def _parse_class(
        self,
        refid: str,
        kind: str,
    ) -> DoxygenClass | None:

        if not refid:
            return None

        xml_path = (
            self.xml_directory
            / f"{refid}.xml"
        )

        if not xml_path.exists():
            return None

        root = ET.parse(
            xml_path
        ).getroot()

        compound = root.find(
            ".//compounddef"
        )

        if compound is None:
            return None

        name = xml_text(
            compound.find("compoundname")
        )

        brief = xml_text(
            compound.find("briefdescription")
        )

        description = xml_text(
            compound.find("detaileddescription")
        )

        return DoxygenClass(
            name=name,
            kind=kind,
            brief=brief,
            description=description,
        )


# ============================================================================
# Kconfig Parser
# ============================================================================

class KconfigParser:
    """
    Lightweight Kconfig documentation parser.

    This parser intentionally keeps Kconfig parsing separate from the
    documentation generation layer.

    If kconfiglib is installed, it is used to obtain evaluated symbol
    information from the generated .config.
    """

    def __init__(
        self,
        kconfig_path: Path,
        config_path: Path,
    ) -> None:

        self.kconfig_path = kconfig_path
        self.config_path = config_path

    # ------------------------------------------------------------------------
    # Parse
    # ------------------------------------------------------------------------

    def parse(self) -> list[KconfigSymbol]:

        try:

            import kconfiglib

        except ImportError:

            log_warning(
                "kconfiglib is not installed. "
                "Using basic .config parsing."
            )

            return self._parse_config_file()

        return self._parse_with_kconfiglib(
            kconfiglib
        )

    # ------------------------------------------------------------------------
    # kconfiglib
    # ------------------------------------------------------------------------

    def _parse_with_kconfiglib(
        self,
        kconfiglib,
    ) -> list[KconfigSymbol]:

        log_info(
            f"Loading Kconfig: {self.kconfig_path}"
        )

        kconf = kconfiglib.Kconfig(
            str(self.kconfig_path)
        )

        kconf.load_config(
            str(self.config_path)
        )

        symbols: list[KconfigSymbol] = []

        for symbol in kconf.unique_defined_syms:

            name = symbol.name

            if not name:
                continue

            prompt = ""
            help_text = ""

            # Prompt and help are stored in MenuNode,
            # not directly in Symbol.
            for node in symbol.nodes:

                if node.prompt and not prompt:
                    prompt = node.prompt[0]

                if node.help and not help_text:
                    help_text = node.help

            value = symbol.str_value

            symbol_type = (
                kconfiglib.TYPE_TO_STR.get(
                    symbol.type,
                    "",
                )
            )

            symbols.append(
                KconfigSymbol(
                    name=name,
                    type=symbol_type,
                    prompt=prompt,
                    help_text=help_text,
                    value=value,
                )
            )

        symbols.sort(
            key=lambda item: item.name
        )

        return symbols

    # ------------------------------------------------------------------------
    # Basic fallback
    # ------------------------------------------------------------------------

    def _parse_config_file(
        self,
    ) -> list[KconfigSymbol]:

        symbols: list[KconfigSymbol] = []

        with self.config_path.open(
            "r",
            encoding="utf-8",
        ) as file:

            for line in file:

                line = line.strip()

                if not line:
                    continue

                if line.startswith("#"):
                    continue

                if "=" not in line:
                    continue

                name, value = line.split(
                    "=",
                    1,
                )

                name = name.strip()
                value = value.strip()

                if not name:
                    continue

                symbols.append(
                    KconfigSymbol(
                        name=name,
                        value=value,
                    )
                )

        return symbols


# ============================================================================
# Documentation Generator
# ============================================================================

class DocumentationGenerator:
    """Generate NxtCore Markdown documentation."""

    def __init__(
        self,
        output_directory: Path,
        version: str,
    ) -> None:

        self.output_directory = output_directory
        self.version = version

        self.api_directory = (
            output_directory / "api"
        )

        self.config_directory = (
            output_directory / "config"
        )

    # ------------------------------------------------------------------------
    # Prepare
    # ------------------------------------------------------------------------

    def prepare(self) -> None:

        self.output_directory.mkdir(
            parents=True,
            exist_ok=True,
        )

        self.api_directory.mkdir(
            parents=True,
            exist_ok=True,
        )

        self.config_directory.mkdir(
            parents=True,
            exist_ok=True,
        )

    # ------------------------------------------------------------------------
    # Generate everything
    # ------------------------------------------------------------------------

    def generate(
        self,
        files: Iterable[DoxygenFile],
        classes: Iterable[DoxygenClass],
        symbols: Iterable[KconfigSymbol],
    ) -> None:

        files = list(files)
        classes = list(classes)
        symbols = list(symbols)

        self.prepare()

        self._generate_index(
            files,
            classes,
            symbols,
        )

        self._generate_api_index(
            files,
            classes,
        )

        self._generate_file_pages(
            files
        )

        self._generate_class_pages(
            classes
        )

        self._generate_config_page(
            symbols
        )

        self._generate_build_info()

    # ------------------------------------------------------------------------
    # Main index
    # ------------------------------------------------------------------------

    def _generate_index(
        self,
        files: list[DoxygenFile],
        classes: list[DoxygenClass],
        symbols: list[KconfigSymbol],
    ) -> None:

        output = self.output_directory / "index.md"

        lines = [
            "# NxtCore-SRT",
            "",
            "## Secure Real-Time Operating System",
            "",
            f"**Version:** {self.version}",
            "",
            "NxtCore-SRT generated documentation.",
            "",
            "## Documentation",
            "",
            "- [API Documentation](api/index.md)",
            "- [Configuration Reference](config/index.md)",
            "",
            "## Summary",
            "",
            f"- Source files: {len(files)}",
            f"- Classes / structs: {len(classes)}",
            f"- Configuration symbols: {len(symbols)}",
            "",
        ]

        output.write_text(
            "\n".join(lines),
            encoding="utf-8",
        )

    # ------------------------------------------------------------------------
    # API index
    # ------------------------------------------------------------------------

    def _generate_api_index(
        self,
        files: list[DoxygenFile],
        classes: list[DoxygenClass],
    ) -> None:

        output = (
            self.api_directory
            / "index.md"
        )

        lines = [
            "# NxtCore API Reference",
            "",
            f"Version: **{self.version}**",
            "",
            "## Source Files",
            "",
        ]

        for item in files:

            filename = (
                safe_filename(item.name)
                + ".md"
            )

            lines.append(
                f"- [{item.name}]({filename})"
            )

        lines.extend([
            "",
            "## Classes and Structures",
            "",
        ])

        for item in classes:

            filename = (
                safe_filename(item.name)
                + ".md"
            )

            lines.append(
                f"- [{item.name}]({filename})"
            )

        lines.append("")

        output.write_text(
            "\n".join(lines),
            encoding="utf-8",
        )

    # ------------------------------------------------------------------------
    # File pages
    # ------------------------------------------------------------------------

    def _generate_file_pages(
        self,
        files: list[DoxygenFile],
    ) -> None:

        for item in files:

            filename = (
                safe_filename(item.name)
                + ".md"
            )

            output = (
                self.api_directory
                / filename
            )

            lines = [
                f"# `{item.name}`",
                "",
            ]

            if item.path:
                lines.extend([
                    f"**Source:** `{item.path}`",
                    "",
                ])

            if item.brief:
                lines.extend([
                    item.brief,
                    "",
                ])

            if item.description:
                lines.extend([
                    "## Description",
                    "",
                    item.description,
                    "",
                ])

            output.write_text(
                "\n".join(lines),
                encoding="utf-8",
            )

    # ------------------------------------------------------------------------
    # Class pages
    # ------------------------------------------------------------------------

    def _generate_class_pages(
        self,
        classes: list[DoxygenClass],
    ) -> None:

        for item in classes:

            filename = (
                safe_filename(item.name)
                + ".md"
            )

            output = (
                self.api_directory
                / filename
            )

            lines = [
                f"# `{item.name}`",
                "",
                f"**Type:** {item.kind}",
                "",
            ]

            if item.brief:
                lines.extend([
                    item.brief,
                    "",
                ])

            if item.description:
                lines.extend([
                    "## Description",
                    "",
                    item.description,
                    "",
                ])

            output.write_text(
                "\n".join(lines),
                encoding="utf-8",
            )

    # ------------------------------------------------------------------------
    # Configuration
    # ------------------------------------------------------------------------

    def _generate_config_page(
        self,
        symbols: list[KconfigSymbol],
    ) -> None:

        output = (
            self.config_directory
            / "index.md"
        )

        lines = [
            "# NxtCore Configuration Reference",
            "",
            f"Version: **{self.version}**",
            "",
            "| Symbol | Type | Value | Prompt |",
            "|---|---|---|---|",
        ]

        for symbol in symbols:

            prompt = (
                symbol.prompt
                .replace("|", "\\|")
                .replace("\n", " ")
            )

            value = (
                symbol.value
                .replace("|", "\\|")
            )

            symbol_type = (
                symbol.type or "-"
            )

            lines.append(
                f"| `{symbol.name}` "
                f"| {symbol_type} "
                f"| `{value}` "
                f"| {prompt} |"
            )

        lines.extend([
            "",
            "## Symbol Details",
            "",
        ])

        for symbol in symbols:

            lines.extend([
                f"### `{symbol.name}`",
                "",
            ])

            if symbol.prompt:
                lines.extend([
                    f"**Description:** {symbol.prompt}",
                    "",
                ])

            if symbol.type:
                lines.extend([
                    f"**Type:** `{symbol.type}`",
                    "",
                ])

            lines.extend([
                f"**Current value:** `{symbol.value}`",
                "",
            ])

            if symbol.help_text:
                lines.extend([
                    "**Help:**",
                    "",
                    symbol.help_text,
                    "",
                ])

        output.write_text(
            "\n".join(lines),
            encoding="utf-8",
        )

    # ------------------------------------------------------------------------
    # Build information
    # ------------------------------------------------------------------------

    def _generate_build_info(self) -> None:

        output = (
            self.output_directory
            / "build-info.md"
        )

        lines = [
            "# Documentation Build Information",
            "",
            f"- NxtCore version: `{self.version}`",
            f"- Generator: `NxtDoc {NXTDOC_VERSION}`",
            "",
        ]

        output.write_text(
            "\n".join(lines),
            encoding="utf-8",
        )


# ============================================================================
# Main
# ============================================================================

def main() -> int:

    parser = create_argument_parser()

    args = parser.parse_args()

    try:

        log_info(
            f"NxtDoc {NXTDOC_VERSION}"
        )

        log_info(
            f"NxtCore version: {args.version}"
        )

        # --------------------------------------------------------------------
        # Validate
        # --------------------------------------------------------------------

        log_info(
            "Validating inputs..."
        )

        validate_inputs(args)

        # --------------------------------------------------------------------
        # Parse Doxygen
        # --------------------------------------------------------------------

        log_info(
            "Parsing Doxygen XML..."
        )

        doxygen_parser = DoxygenParser(
            args.doxygen
        )

        files, classes = (
            doxygen_parser.parse()
        )

        log_info(
            f"Doxygen files: {len(files)}"
        )

        log_info(
            f"Doxygen classes/structs: {len(classes)}"
        )

        # --------------------------------------------------------------------
        # Parse Kconfig
        # --------------------------------------------------------------------

        log_info(
            "Parsing Kconfig configuration..."
        )

        kconfig_parser = KconfigParser(
            args.kconfig,
            args.config,
        )

        symbols = (
            kconfig_parser.parse()
        )

        log_info(
            f"Kconfig symbols: {len(symbols)}"
        )

        # --------------------------------------------------------------------
        # Generate
        # --------------------------------------------------------------------

        log_info(
            "Generating documentation..."
        )

        generator = DocumentationGenerator(
            args.output,
            args.version,
        )

        generator.generate(
            files,
            classes,
            symbols,
        )

        # --------------------------------------------------------------------
        # Complete
        # --------------------------------------------------------------------

        log_info(
            "Documentation generation completed."
        )

        log_info(
            f"Output: {args.output}"
        )

        return 0

    except KeyboardInterrupt:

        log_error(
            "Documentation generation interrupted."
        )

        return 130

    except Exception as error:

        log_error(
            str(error)
        )

        return 1


# ============================================================================
# Entry Point
# ============================================================================

if __name__ == "__main__":
    sys.exit(main())
    