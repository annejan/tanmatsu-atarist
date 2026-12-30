#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# `reuse lint` for this repository, with one exception. `reuse lint` skips
# the submodules and does not see what the app brings along, so a licence that
# only those use counts as unused: BSD-2-Clause, OFL-1.1 and Unlicense
# (port-kit), Apache-2.0 and BSD-3-Clause (linked libraries) and
# GPL-2.0-or-later (EmuTOS): see LICENSE. Their texts must stay in LICENSES/,
# because they go into metadata/LICENSE with the app. Everything else must be
# compliant.
#   tools/reuse-check.sh

set -euo pipefail
cd "$(dirname "$0")/.."

for l in Apache-2.0 BSD-2-Clause BSD-3-Clause GPL-2.0-or-later OFL-1.1 Unlicense; do
    test -f "LICENSES/$l.txt" || { echo "LICENSES/$l.txt is missing"; exit 1; }
done

# reuse lint exits 1 on any finding: the check below decides.
report=$(reuse lint --json || true)
printf '%s' "$report" | python3 -c '
import json, sys
ELSEWHERE = {"Apache-2.0", "BSD-2-Clause", "BSD-3-Clause", "GPL-2.0-or-later", "OFL-1.1", "Unlicense"}
report = json.load(sys.stdin)
problems = {k: v for k, v in report["non_compliant"].items() if v}
unused = set(problems.pop("unused_licenses", []))
if unused - ELSEWHERE:
    problems["unused_licenses"] = sorted(unused - ELSEWHERE)
if problems:
    print(json.dumps(problems, indent=2))
    sys.exit(1)
print("REUSE: compliant (some licences are used by submodules, libraries and EmuTOS only)")
'
