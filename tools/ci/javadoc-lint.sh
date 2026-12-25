#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Newly written C modules under code/ document every function definition in standard Javadoc style:
# a block that opens with /** directly above the definition, a summary line, one @param per parameter and
# an @return unless the function returns void. A canonical @note block may follow the tags and is not checked. Only .c files that the commits in CI_COMMITS add are checked (default:
# everything since the merge base with the trunk), so old modules are brought to the standard as they are rewritten.
set -eu
cd "$(dirname "$0")/../.."

commits=${CI_COMMITS:-}
if [ -z "$commits" ]; then
    trunk=$(git for-each-ref --format='%(refname)' 'refs/remotes/*/main' 'refs/heads/main' | head -n 1)
    base=$([ -n "$trunk" ] && git merge-base HEAD "$trunk" 2>/dev/null || git rev-parse HEAD~1 2>/dev/null) || {
        echo "javadoc-lint: no CI_COMMITS and no trunk ref to find the merge base" >&2
        exit 1
    }
    commits=$(git rev-list --no-merges "$base..HEAD")
fi

check_file() {
    awk -v file="$1" '
    function trim(s) { gsub(/^[ \t]+|[ \t]+$/, "", s); return s }
    function report(msg) { printf "javadoc-lint: %s:%d: %s %s\n", file, startline, fname, msg > "/dev/stderr"; bad = 1 }
    function split_params(inner, out,    n, depth, cur, i, ch) {
        n = 0; depth = 0; cur = ""
        for (i = 1; i <= length(inner); i++) {
            ch = substr(inner, i, 1)
            if (ch == "(") depth++
            if (ch == ")") depth--
            if (ch == "," && depth == 0) { out[++n] = trim(cur); cur = "" } else cur = cur ch
        }
        if (trim(cur) != "") out[++n] = trim(cur)
        return n
    }
    function evaluate(    lp, rp, head, rtype, inner, params, n, i, p, name, summary, tags, seen, l, lines, k, tok) {
        lp = index(sig, "(")
        head = substr(sig, 1, lp - 1)
        rp = 0
        for (i = length(sig); i > lp; i--) if (substr(sig, i, 1) == ")") { rp = i; break }
        if (!rp) return
        inner = substr(sig, lp + 1, rp - lp - 1)
        match(head, /[A-Za-z_][A-Za-z0-9_]*[ \t]*$/)
        fname = trim(substr(head, RSTART))
        rtype = trim(substr(head, 1, RSTART - 1))
        if (!startdoc) { report("has no /** comment directly above it"); return }
        n = split(docsave, lines, "\n")
        summary = 0
        for (k = 1; k <= n; k++) {
            l = lines[k]
            sub(/^[ \t]*\/\*\*/, "", l); sub(/\*\/[ \t]*$/, "", l); sub(/^[ \t]*\*+/, "", l)
            l = trim(l)
            if (l == "") continue
            if (substr(l, 1, 1) == "@") break
            summary = 1
            break
        }
        if (!summary) report("has no summary line before its tags")
        delete seen
        hasreturn = 0
        for (k = 1; k <= n; k++) {
            l = lines[k]
            sub(/^[ \t]*\/\*\*/, "", l); sub(/^[ \t]*\*+/, "", l); l = trim(l)
            if (l ~ /^@param[ \t]+/) { split(l, tok, /[ \t]+/); seen[tok[2]] = 1 }
            if (l ~ /^@return([ \t]|$)/) hasreturn = 1
        }
        delete params
        n = split_params(inner, params)
        for (i = 1; i <= n; i++) {
            p = params[i]
            if (p == "void" || p == "..." || p == "") continue
            if (match(p, /\([ \t]*\*[ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*\)/)) {
                name = substr(p, RSTART, RLENGTH); gsub(/[^A-Za-z0-9_]/, "", name)
            } else {
                sub(/\[[^]]*\][ \t]*$/, "", p)
                match(p, /[A-Za-z_][A-Za-z0-9_]*[ \t]*$/)
                name = trim(substr(p, RSTART))
            }
            if (!(name in seen)) report("is missing @param " name)
        }
        if (!(rtype ~ /(^|[ \t])void[ \t]*$/) && !hasreturn) report("is missing @return")
    }
    BEGIN { adjacent = 0; indoc = 0; pending = 0; bad = 0 }
    {
        line = $0
        if (indoc) {
            doc = doc "\n" line
            if (line ~ /\*\//) { indoc = 0; docs = doc; adjacent = 1 }
            next
        }
        if (line ~ /^\/\*\*/) {
            doc = line
            if (line ~ /\*\//) { docs = doc; adjacent = 1 } else indoc = 1
            next
        }
        if (line ~ /^[ \t]*$/) next
        if (pending) {
            sig = sig " " line
            if (line ~ /\{[ \t]*$/) { evaluate(); pending = 0 }
            else if (line ~ /;[ \t]*$/) pending = 0
            adjacent = 0
            next
        }
        if (line ~ /^[A-Za-z_]/ && line !~ /^(typedef|extern|return|if|else|for|while|switch|case|goto)([ \t]|$)/ \
            && line ~ /^[^=(]*[A-Za-z_][A-Za-z0-9_]*[ \t]*\(/) {
            startline = NR; sig = line; startdoc = adjacent; docsave = docs
            if (line ~ /\{[ \t]*$/) evaluate()
            else if (line !~ /;[ \t]*$/) pending = 1
        }
        adjacent = 0
    }
    END { exit bad }' "$1"
}

fail=0
for sha in $commits; do
    # No pathspec here: it would hide the other side of a rename, and a moved file is not a new one.
    # Assigned on its own so set -e stops on a commit git cannot read.
    added=$(git diff-tree -r -M --no-commit-id --name-only --diff-filter=A "$sha")
    for path in $added; do
        [ -f "$path" ] || continue
        case "$path" in
            code/*.c) check_file "$path" || fail=1 ;;
        esac
    done
done
if [ "$fail" -ne 0 ]; then
    echo "javadoc-lint: CakeUnbakeFramework documentation wants /** summary, @param per parameter, @return and an optional @note */ above every function in a new C module" >&2
    exit 1
fi
echo "javadoc-lint: ok"
