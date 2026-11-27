#!/bin/bash
# 11/27/2026: The installer is linux_install.sh, for any x86_64 Linux
# (RHEL 8, 9 and 10 get their own builds). This name is kept for the
# instructions and scripts that use it.
cd $(dirname $0)
exec ./linux_install.sh "$@"
