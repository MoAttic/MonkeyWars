#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The record gate: verify game records in the x86_64 build hold the i386 layout.
#
# Usage:
#   record_layouts.sh dump BUILD_DIR OUT_TSV
#   record_layouts.sh compare --i386 BUILD32_OR_TSV --x86_64 BUILD64_OR_TSV [--host-only FILE] [--save DIR]
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
DEFAULT_HOST_ONLY="$HERE/host-only-records.txt"

die() {
    printf 'record_layouts: %s\n' "$*" >&2
    exit 1
}

# Dump records from all .o files under BUILD_DIR/{decomp,decomp-image} into sorted TSV:
# R <tab> kind <tab> name <tab> tag <tab> aliases_csv <tab> file <tab> line <tab> top <tab> size <tab> members_spec
# where members_spec is semicolon-separated "mname:off:bits".
dump_obj() {
    obj=$1
    {
        printf '===RAWLINE===\n'
        readelf --debug-dump=rawline "$obj" 2>/dev/null || true
        printf '===INFO===\n'
        readelf --debug-dump=info "$obj" 2>/dev/null || true
    } | awk '
    function trim(s) { gsub(/^[[:space:]]+|[[:space:]]+$/, "", s); return s }
    function val_of(line,    idx, v) {
        idx = index(line, ":")
        if (idx == 0) return ""
        v = substr(line, idx + 1)
        # Handle "(indirect string, offset: 0x...): actual"
        if (v ~ /\):[[:space:]]*/) {
            sub(/^.*\):[[:space:]]*/, "", v)
        }
        return trim(v)
    }
    function norm_path(p,    i) {
        gsub(/\\/, "/", p)
        i = index(p, "/code/game/")
        if (i > 0) return "code/game/" substr(p, i + 11)
        i = index(p, "ragewars-decomp/")
        if (i > 0) return "code/game/" substr(p, i + 16)
        if (index(p, "code/game/") == 1) return p
        return ""
    }
    function flush_member() {
        if (in_member && rec_active) {
            if (m_name == "") m_name = "-"
            if (m_off == "") m_off = "0"
            if (m_bits == "") m_bits = "0"
            spec = m_name ":" m_off ":" m_bits
            rec_members = (rec_members == "" ? spec : rec_members ";" spec)
        }
        in_member = 0; m_name = ""; m_off = ""; m_bits = ""
    }
    function flush_record(    file_p, np, rname, rtag, key, aliases) {
        flush_member()
        if (!rec_active) return
        rec_active = 0
        if (rec_decl == 1 || rec_size == "") return
        file_p = files[cu_idx, rec_file]
        if (file_p == "") return
        np = norm_path(file_p)
        if (np == "") return
        rtag = rec_name
        rname = (rtag != "" ? rtag : "anon@" rec_line)
        key = rec_kind "\t" rname "\t" np
        rec_kind_by_off[rec_off] = rec_kind
        rec_key_by_off[rec_off] = key
        rec_tag_by_key[key] = rtag
        rec_line_by_key[key] = rec_line
        rec_top_by_key[key] = (rec_depth == 1 ? 1 : 0)
        rec_size_by_key[key] = rec_size
        rec_members_by_key[key] = rec_members
        all_keys[key] = 1
    }
    BEGIN {
        section = ""
        lcu = 0; in_dir = 0; in_file = 0; lver = 4
        cu_idx = 0; rec_active = 0; in_member = 0; in_typedef = 0
    }
    /^===RAWLINE===$/ { section = "line"; next }
    /^===INFO===$/ { section = "info"; next }

    section == "line" {
        if ($0 ~ /^[[:space:]]*Offset:[[:space:]]+(0x)?[0-9a-fA-F]+/) {
            lcu++
            in_dir = 0; in_file = 0; lver = 4
            next
        }
        if ($0 ~ /^[[:space:]]*DWARF Version:[[:space:]]+/) {
            lver = $NF + 0
            next
        }
        if ($0 ~ /The Directory Table/) { in_dir = 1; in_file = 0; next }
        if ($0 ~ /The File Name Table/) { in_dir = 0; in_file = 1; next }
        if ($0 ~ /Line Number Statements/) { in_dir = 0; in_file = 0; next }
        if (in_dir && $0 ~ /^[[:space:]]*[0-9]+[[:space:]]+/) {
            idx = $1 + 0
            sub(/^[[:space:]]*[0-9]+[[:space:]]+/, "")
            # DWARF5 may prefix with "(indirect line string, ...): "
            if ($0 ~ /\):[[:space:]]*/) sub(/^.*\):[[:space:]]*/, "")
            dirs[lcu, idx] = trim($0)
            next
        }
        if (in_file && $0 ~ /^[[:space:]]*[0-9]+[[:space:]]+/) {
            idx = $1 + 0
            dir_idx = $2 + 0
            if (lver >= 5) {
                # Entry Dir Name (or Entry Dir MD5 Name)
                sub(/^[[:space:]]*[0-9]+[[:space:]]+[0-9]+[[:space:]]+/, "")
                if ($0 ~ /\):[[:space:]]*/) sub(/^.*\):[[:space:]]*/, "")
                fname = trim($0)
                if (fname ~ /^[0-9a-f]+[[:space:]]+/ && match(fname, /^[0-9a-f]+/) && RLENGTH == 32) {
                    sub(/^[0-9a-f]+[[:space:]]+/, "", fname)
                }
            } else {
                # Entry Dir Time Size Name
                sub(/^[[:space:]]*[0-9]+[[:space:]]+[0-9]+[[:space:]]+[0-9]+[[:space:]]+[0-9]+[[:space:]]+/, "")
                fname = trim($0)
            }
            if (fname != "" && substr(fname, 1, 1) != "/" && dirs[lcu, dir_idx] != "") {
                files[lcu, idx] = dirs[lcu, dir_idx] "/" fname
            } else {
                files[lcu, idx] = fname
            }
            next
        }
        next
    }

    section == "info" {
        if ($0 ~ /^[[:space:]]*Compilation Unit @/) {
            flush_record()
            cu_idx++
            in_typedef = 0
            next
        }
        if ($0 ~ /^[[:space:]]*<[0-9]+><[0-9a-fA-F]+>:/) {
            depth = $0
            sub(/^[[:space:]]*</, "", depth)
            sub(/>.*$/, "", depth)
            depth = depth + 0
            off = $0
            sub(/^[^<]*<[0-9]+></, "", off)
            sub(/>.*$/, "", off)
            off = tolower(off)

            if (in_typedef && td_name != "" && td_type != "") {
                td_alias[td_type] = (td_alias[td_type] == "" ? td_name : td_alias[td_type] "," td_name)
            }
            in_typedef = 0; td_name = ""; td_type = ""

            if (rec_active && depth <= rec_depth) {
                flush_record()
            } else if (in_member && depth <= mem_depth) {
                flush_member()
            }

            if ($0 ~ /\(DW_TAG_structure_type\)/ || $0 ~ /\(DW_TAG_union_type\)/) {
                flush_record()
                rec_active = 1
                rec_kind = ($0 ~ /union_type/ ? "union" : "struct")
                rec_depth = depth
                rec_off = off
                rec_name = ""; rec_size = ""; rec_file = 0; rec_line = 0; rec_decl = 0; rec_members = ""
            } else if (rec_active && depth == rec_depth + 1 && $0 ~ /\(DW_TAG_member\)/) {
                flush_member()
                in_member = 1
                mem_depth = depth
                m_name = ""; m_off = "0"; m_bits = "0"
            } else if ($0 ~ /\(DW_TAG_typedef\)/) {
                in_typedef = 1
                td_name = ""; td_type = ""
            }
            next
        }
        if (in_typedef) {
            if ($0 ~ /DW_AT_name[[:space:]]*:/) td_name = val_of($0)
            else if ($0 ~ /DW_AT_type[[:space:]]*:/) {
                v = val_of($0)
                gsub(/[<>\[\]]/, "", v)
                sub(/^0x/, "", v)
                td_type = tolower(v)
            }
            next
        }
        if (in_member) {
            if ($0 ~ /DW_AT_name[[:space:]]*:/) m_name = val_of($0)
            else if ($0 ~ /DW_AT_data_member_location[[:space:]]*:/) {
                v = val_of($0)
                if (v ~ /plus_uconst:/) {
                    sub(/^.*plus_uconst:[[:space:]]*/, "", v)
                    sub(/[^0-9].*$/, "", v)
                }
                m_off = (v + 0) ""
            } else if ($0 ~ /DW_AT_bit_size[[:space:]]*:/) {
                m_bits = (val_of($0) + 0) ""
            }
            next
        }
        if (rec_active) {
            if ($0 ~ /DW_AT_name[[:space:]]*:/) rec_name = val_of($0)
            else if ($0 ~ /DW_AT_byte_size[[:space:]]*:/) rec_size = (val_of($0) + 0) ""
            else if ($0 ~ /DW_AT_decl_file[[:space:]]*:/) rec_file = (val_of($0) + 0)
            else if ($0 ~ /DW_AT_decl_line[[:space:]]*:/) rec_line = (val_of($0) + 0)
            else if ($0 ~ /DW_AT_declaration[[:space:]]*:/) rec_decl = 1
            next
        }
    }
    END {
        flush_record()
        if (in_typedef && td_name != "" && td_type != "") {
            td_alias[td_type] = (td_alias[td_type] == "" ? td_name : td_alias[td_type] "," td_name)
        }
        for (off in rec_key_by_off) {
            if (off in td_alias) {
                k = rec_key_by_off[off]
                aliases_by_key[k] = (aliases_by_key[k] == "" ? td_alias[off] : aliases_by_key[k] "," td_alias[off])
            }
        }
        for (k in all_keys) {
            split(k, parts, "\t")
            printf "R\t%s\t%s\t%s\t%s\t%s\t%d\t%d\t%s\t%s\n", \
                parts[1], parts[2], rec_tag_by_key[k], aliases_by_key[k], parts[3], \
                rec_line_by_key[k] + 0, rec_top_by_key[k] + 0, rec_size_by_key[k], rec_members_by_key[k]
        }
    }'
}

cmd_dump() {
    bdir=$1
    out_tsv=$2
    [ -d "$bdir" ] || die "build directory does not exist: $bdir"
    tmp_raw=$(mktemp)
    for sub in decomp decomp-image; do
        [ -d "$bdir/$sub" ] || continue
        find "$bdir/$sub" -type f -name '*.o' | LC_ALL=C sort | while IFS= read -r obj; do
            dump_obj "$obj" >> "$tmp_raw"
        done
    done
    # Deduplicate by key (kind, name, file), keeping richest member list.
    awk -F'\t' '
    {
        k = $2 "\t" $3 "\t" $6
        if (!(k in row) || length($10) > length(best_m[k])) {
            row[k] = $0
            best_m[k] = $10
        }
    }
    END {
        for (k in row) print row[k]
    }' "$tmp_raw" | LC_ALL=C sort > "$out_tsv"
    rm -f -- "$tmp_raw"
}

cmd_compare() {
    i386_arg=""
    x64_arg=""
    host_only="$DEFAULT_HOST_ONLY"
    save_dir=""
    while [ "$#" -gt 0 ]; do
        case "$1" in
            --i386) i386_arg=$2; shift 2 ;;
            --x86_64) x64_arg=$2; shift 2 ;;
            --host-only) host_only=$2; shift 2 ;;
            --save) save_dir=$2; shift 2 ;;
            --uses) shift ;;
            --jobs|--work) shift 2 ;;
            *) die "unknown option: $1" ;;
        esac
    done
    [ -n "$i386_arg" ] && [ -n "$x64_arg" ] || die "usage: record_layouts.sh compare --i386 DIR|TSV --x86_64 DIR|TSV [--host-only FILE] [--save DIR]"

    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT

    if [ -d "$i386_arg" ]; then
        f32="$tmp/i386.tsv"
        cmd_dump "$i386_arg" "$f32"
    else
        f32=$i386_arg
    fi
    if [ -d "$x64_arg" ]; then
        f64="$tmp/x86_64.tsv"
        cmd_dump "$x64_arg" "$f64"
    else
        f64=$x64_arg
    fi
    if [ -n "$save_dir" ]; then
        mkdir -p "$save_dir"
        cp -- "$f32" "$save_dir/i386.tsv"
        cp -- "$f64" "$save_dir/x86_64.tsv"
    fi

    if [ ! -f "$host_only" ]; then
        : > "$tmp/empty_host_only"
        host_only="$tmp/empty_host_only"
    fi

    awk -F'\t' '
    FILENAME == ARGV[1] {
        sub(/\r$/, "")
        if ($0 ~ /^[[:space:]]*$/ || $0 ~ /^[[:space:]]*#/) next
        if (NF < 2 || $1 == "" || $2 == "") {
            printf "record_layouts: host-only entry without reason: %s\n", $0 > "/dev/stderr"
            exit 2
        }
        ho[$1] = $2
        ho_order[++nho] = $1
        next
    }
    FILENAME == ARGV[2] {
        k = $2 " " $3 " " $6
        sz32[k] = $9
        mem32[k] = $10
        tag32[k] = $4
        alias32[k] = $5
        name32[k] = $3
        keys[++nk] = k
        next
    }
    FILENAME == ARGV[3] {
        k = $2 " " $3 " " $6
        sz64[k] = $9
        mem64[k] = $10
        has64[k] = 1
        next
    }
    function member_map(spec, map, order,    n, i, parts, arr) {
        delete map
        delete order
        if (spec == "") return 0
        n = split(spec, arr, ";")
        for (i = 1; i <= n; i++) {
            split(arr[i], parts, ":")
            if (parts[1] != "" && parts[1] != "-") {
                map[parts[1]] = parts[2]
                order[i] = parts[1]
            }
        }
        return n
    }
    function host_match(k,    n, i, a) {
        if (name32[k] in ho) return name32[k]
        if (tag32[k] != "" && tag32[k] in ho) return tag32[k]
        if (alias32[k] != "") {
            n = split(alias32[k], a, ",")
            for (i = 1; i <= n; i++) {
                if (a[i] in ho) return a[i]
            }
        }
        return ""
    }
    END {
        diffs = 0
        ho_diffs = 0
        for (i = 1; i <= nk; i++) {
            k = keys[i]
            if (!(k in has64)) continue
            reasons = ""
            if (sz32[k] != sz64[k]) {
                reasons = "size " sz32[k] " -> " sz64[k]
            }
            n32 = member_map(mem32[k], m32, o32)
            member_map(mem64[k], m64, o64)
            for (j = 1; j <= n32; j++) {
                mn = o32[j]
                if (mn == "") continue
                if (!(mn in m64)) {
                    r = "member " mn " is not in the other build"
                    reasons = (reasons == "" ? r : reasons "; " r)
                } else if (m32[mn] != m64[mn]) {
                    r = mn " offset " m32[mn] " -> " m64[mn]
                    reasons = (reasons == "" ? r : reasons "; " r)
                }
            }
            if (reasons != "") {
                hm = host_match(k)
                if (hm != "") {
                    ho_used[hm] = 1
                    ho_diffs++
                    printf "HOST_ONLY %s (%s): %s\n", k, ho[hm], reasons
                } else {
                    diffs++
                    printf "DIFF %s: %s\n", k, reasons
                }
            }
        }
        stale = 0
        for (i = 1; i <= nho; i++) {
            nm = ho_order[i]
            if (!(nm in ho_used)) {
                stale++
                printf "STALE host only entry %s\n", nm
            }
        }
        printf "records that differ: %d\n", diffs
        printf "host only records that differ: %d\n", ho_diffs
        if (diffs > 0 || stale > 0) exit 1
    }' "$host_only" "$f32" "$f64"
}

[ "$#" -ge 1 ] || die "usage: record_layouts.sh dump|compare ..."
sub=$1
shift
case "$sub" in
    dump)
        [ "$#" -ge 2 ] || die "usage: record_layouts.sh dump BUILD_DIR OUT_TSV"
        cmd_dump "$1" "$2"
        ;;
    compare)
        cmd_compare "$@"
        ;;
    *)
        die "unknown subcommand: $sub"
        ;;
esac
