#!/usr/bin/env python3
"""Checks package files the way a graphical installer does before it installs.

    tools/check_deb.py FILE.deb...

The installers made on aptdaemon and its forks (aptkit on FuriOS, the one of
Linux Mint) read a package file with python-apt and refuse it when its
control has no valid Installed-Size or when APT cannot satisfy what it
depends on. This runs the same checks, on the system the packages are for,
without installing anything. Exit status: 0 good, 1 a package would be
refused.
"""
import sys

import apt
import apt.debfile

NEEDED = ("Package", "Version", "Architecture", "Maintainer", "Description", "Installed-Size")


def problems(path, cache):
    try:
        deb = apt.debfile.DebPackage(path, cache)
    except Exception as error:  # what the installers catch: anything is "not a package"
        return None, ["cannot be read: %s" % error]
    found = ["no %s field" % field for field in NEEDED if field not in deb]
    if "Installed-Size" in deb:
        try:
            if int(deb["Installed-Size"].replace(",", "")) <= 0:
                found.append("Installed-Size is not positive")
        except ValueError:
            found.append("Installed-Size is not a number: %s" % deb["Installed-Size"])
    try:
        if not deb.check():
            found.append(deb._failure_string or "the check of APT failed")
    except Exception as error:
        found.append("the dependencies cannot be worked out: %s" % error)
    return deb, found


def main(paths):
    cache = apt.Cache()
    refused = 0
    for path in paths:
        deb, found = problems(path, cache)
        if found:
            refused += 1
            print("REFUSED %s" % path)
            for line in found:
                print("    %s" % line)
            continue
        install, remove, _unauthenticated = deb.required_changes
        print("ok   %s: %s %s (%s), %s KiB installed" % (
            path, deb["Package"], deb["Version"], deb["Architecture"], deb["Installed-Size"]))
        print("     also installs: %s" % (" ".join(sorted(install)) or "nothing"))
        print("     removes: %s" % (" ".join(sorted(remove)) or "nothing"))
    return 1 if refused or not paths else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
