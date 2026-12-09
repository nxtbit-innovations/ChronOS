"""Resolve Kconfig choices and generate matching build inputs."""

from pathlib import Path
import re
import sys

import kconfiglib


def main():
    root, config, header = sys.argv[1:]
    previous = Path(config).read_text(encoding="utf-8")
    kconf = kconfiglib.Kconfig(root)
    kconf.load_config(config)

    # Preserve supported fixed-priority selections from the numeric menu.
    has_choice = re.search(
        r"^CONFIG_NXT_SCHED_(?:FIXED_PRIORITY|PRIORITY_RR)=y$",
        previous,
        re.MULTILINE,
    )
    if not has_choice and re.search(
        r"^CONFIG_NXT_SCHEDULER_POLICY=0$", previous, re.MULTILINE
    ):
        kconf.syms["NXT_SCHED_FIXED_PRIORITY"].set_value(2)

    kconf.write_config(config, save_old=False)
    kconf.write_autoconf(header)


if __name__ == "__main__":
    main()
