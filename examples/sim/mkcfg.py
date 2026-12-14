# Copyright (c) 2026 Tim Wensky
# SPDX-License-Identifier: MIT
#
"""
writes a copy of a configuration of the kernel with other values for some of
its switches. the runs in the simulator take the template configuration of
the kernel this way, so nothing but the switches named differs from it.

usage: python -B -I mkcfg.py <folder of microPlasma_cfg.hpp> <folder for the copy> <NAME>=<value> ...

every switch named must be defined exactly once in the configuration, as
#define <NAME> <value> at the start of a line; the value ends at the comment
of the line or at its end. anything else ends with an error, and nothing is
written. a switch named twice takes the later value. the rest of the file
stays as it is, byte for byte; a value shorter than the one it replaces is
filled up with blanks, so the comment behind it stays in its column.
"""
import io
import os
import re
import sys

NAME = "microPlasma_cfg.hpp"


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)

    source, target = sys.argv[1], sys.argv[2]
    text = io.open(os.path.join(source, NAME), encoding="utf-8", newline="").read()

    for item in sys.argv[3:]:
        name, separator, value = item.partition("=")

        if (not separator) or (not re.fullmatch(r"\w+", name)) or (not re.fullmatch(r"\S+", value)):
            sys.exit("not <NAME>=<value>: %s" % item)

        # the name, the value up to the blanks ahead of a comment or of the end, the rest of the line
        pattern = r"^(#define %s[ \t]+)([^\r\n]+?)([ \t]*(?://[^\r\n]*)?\r?)$" % name
        found = re.findall(pattern, text, flags=re.M)

        if len(found) != 1:
            sys.exit("%s is defined %d times in %s, nothing written" % (name, len(found), os.path.join(source, NAME)))

        text = re.sub(pattern, lambda match: match.group(1) + value.ljust(len(match.group(2))) + match.group(3), text, flags=re.M)

        print("%s: %s -> %s" % (name, found[0][1], value))

    os.makedirs(target, exist_ok=True)

    with io.open(os.path.join(target, NAME), "w", encoding="utf-8", newline="") as f:
        f.write(text)

    print("configuration: %s" % os.path.join(target, NAME))


if __name__ == "__main__":
    main()
