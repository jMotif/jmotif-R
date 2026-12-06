#!/usr/bin/env python3
"""Generates the SAX breakpoints in src/sax.cpp and the bits that tests/testthat/test_cuts.R pins.

The breakpoints for alphabet size a are the normal quantiles scipy.stats.norm.ppf(k / a) for
k = 1, ..., a - 1, the doubles saxpy uses. jmotif-sax (Java) holds the same doubles, so the three
libraries agree bit for bit. Each is written with 17 significant digits, which identifies a double
exactly; C++ compilers round such a literal correctly.

Usage (needs scipy):
  python3 tools/normal_cuts.py cpp   # the table for src/sax.cpp
  python3 tools/normal_cuts.py hex   # big-endian IEEE 754 bits, for tests/testthat/test_cuts.R
  python3 tools/normal_cuts.py txt   # one line per size, for comparison with other libraries
"""

import struct
import sys
import textwrap

from scipy.stats import norm


def cuts(a):
    return [float(norm.ppf(k / a)) for k in range(1, a)]


def literal(x):
    s = "%.17g" % x
    assert float(s) == x
    return s


def main(mode):
    sizes = range(2, 21)
    if mode == "cpp":
        print("static const double NORMAL_CUTS[19][19] = {")
        for a in sizes:
            body = ", ".join(literal(x) for x in cuts(a))
            lines = textwrap.wrap("{" + body + "},", width=94)
            print("  // %d\n  " % a + "\n   ".join(lines))
        print("};")
    elif mode == "hex":
        for a in sizes:
            words = ", ".join('"%s"' % struct.pack(">d", x).hex() for x in cuts(a))
            print("  `%d` = c(%s)," % (a, words))
    elif mode == "txt":
        for a in sizes:
            print(" ".join(literal(x) for x in cuts(a)))
    else:
        sys.exit("usage: normal_cuts.py cpp|hex|txt")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "")
