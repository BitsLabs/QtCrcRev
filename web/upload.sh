#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Denali contributors
#
# Upload the static CRC site (web/static/) to Hostinger shared hosting over
# FTPS. The FTP password is read from ~/hostinger_ftp_password (a single line).
#
# Usage:
#   ./web/upload.sh            # upload everything
#   ./web/upload.sh --dry-run  # print what would be uploaded (no network)
#
# Override the defaults with environment variables if needed:
#   HOSTINGER_FTP_HOST           (default: 82.180.175.211)
#   HOSTINGER_FTP_USER           (default: u874186517.binarykernel.com)
#   HOSTINGER_FTP_PASSWORD_FILE  (default: ~/hostinger_ftp_password)

set -uo pipefail

HOST="${HOSTINGER_FTP_HOST:-82.180.175.211}"
USER="${HOSTINGER_FTP_USER:-u874186517.binarykernel.com}"
PASSWORD_FILE="${HOSTINGER_FTP_PASSWORD_FILE:-$HOME/hostinger_ftp_password}"

DRY_RUN=0
if [[ "${1:-}" == "--dry-run" ]]; then
  DRY_RUN=1
fi

# The local folder that maps directly to the web root on the server.
LOCAL_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/static" && pwd)"

if [[ ! -f "$PASSWORD_FILE" ]]; then
  printf 'Missing FTP password file: %s\n' "$PASSWORD_FILE" >&2
  printf 'Create it with a single line containing the password, e.g.:\n' >&2
  printf '  printf "%%s\\n" "your-password" > %s\n' "$PASSWORD_FILE" >&2
  exit 1
fi

password="$(<"$PASSWORD_FILE")"
password="${password%$'\r'}"   # tolerate a Windows CRLF line ending

if [[ -z "$password" ]]; then
  printf 'FTP password file is empty: %s\n' "$PASSWORD_FILE" >&2
  exit 1
fi

# Write a temporary netrc so the password never appears in the process list.
netrc="$(mktemp)"
trap 'rm -f "$netrc"' EXIT
printf 'machine %s login %s password %s\n' "$HOST" "$USER" "$password" > "$netrc"
chmod 600 "$netrc"

# -k: the FTPS certificate is issued for the hostname, not this IP, so skip
#     the certificate name check while still encrypting control + data.
curl_flags=( -k --ssl-reqd --connect-timeout 30 --netrc-file "$netrc" --ftp-create-dirs )

total=0
failed=0

upload() {
  local local_file="$1" remote_path="$2"

  if [[ "$DRY_RUN" -eq 1 ]]; then
    printf 'WOULD UPLOAD  %s -> %s\n' "$remote_path" "$HOST/$remote_path"
    total=$((total + 1))
    return 0
  fi

  if curl -sS "${curl_flags[@]}" -T "$local_file" "ftp://$HOST/$remote_path"; then
    printf 'OK   %s\n' "$remote_path"
  else
    printf 'FAIL %s\n' "$remote_path" >&2
    failed=$((failed + 1))
  fi
  total=$((total + 1))
}

while IFS= read -r -d '' file; do
  rel="${file#"$LOCAL_DIR"/}"
  upload "$file" "$rel"
done < <(find "$LOCAL_DIR" -type f -print0)

if [[ "$DRY_RUN" -eq 1 ]]; then
  printf '\nWould upload %d file(s)\n' "$total"
else
  printf '\nUploaded %d file(s), %d failure(s)\n' "$total" "$failed"
fi

if [[ "$failed" -eq 0 ]]; then
  exit 0
else
  exit 1
fi
