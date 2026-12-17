# SPDX-License-Identifier: GPL-3.0-or-later
# Position zero is the return type or object type. Each later position is a parameter.
{
    for (i = 1; i <= length($4); i++) {
        type = substr($4, i, 1)
        if (type == "-") continue
        other = type == "P" ? "I" : "P"
        if (($1,i,other) in site) {
            print $3, $1, "pointer/integer mismatch at position", i-1, "against", site[$1,i,other]
            failed = 1
        }
        site[$1,i,type] = $3
    }
}
END { exit failed || !NR }
