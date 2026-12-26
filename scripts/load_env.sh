#!/usr/bin/env bash
# Source this file to load Qmini defaults without executing .env as shell code.
qmini_load_env() {
    local file=$1 line key
    [[ -f "$file" ]] || return 0

    while IFS= read -r line || [[ -n "$line" ]]; do
        [[ $line =~ ^(QMINI_[A-Z0-9_]+)= ]] || continue
        key=${BASH_REMATCH[1]}
        # An explicit empty value also overrides the file.
        if [[ -z ${!key+x} ]]; then
            export "${line%$'\r'}"
        fi
    done < "$file"
}

qmini_load_env "$(dirname -- "${BASH_SOURCE[0]}")/../.env"
