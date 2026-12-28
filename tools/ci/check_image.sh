#!/usr/bin/env bash
# Checks in seconds that the token can read Epic's image and that the tag exists, before
# anything slow starts. Needs GHCR_USER, GHCR_TOKEN, IMAGE and IMAGE_TAG.
set -euo pipefail

if [ -z "${GHCR_TOKEN:-}" ]; then
  echo "::error::The secret EPIC_GHCR_TOKEN isn't set. docs/unreal-builds.md has the steps."
  exit 1
fi

name="${IMAGE#ghcr.io/}"

# Asks GitHub what this token may do and whose it is. The log is public, so it only says
# whether that's the expected account, never the name.
describe_token() {
  local headers body status scopes login
  headers=$(mktemp)
  body=$(mktemp)
  status=$(curl --silent --dump-header "$headers" --output "$body" --write-out '%{http_code}' \
    --header "Authorization: Bearer $GHCR_TOKEN" https://api.github.com/user)
  scopes=$(sed --quiet --regexp-extended 's/^x-oauth-scopes: *(.*)$/\1/Ip' "$headers" | tr --delete '\r')
  login=$(jq --raw-output '.login // empty' "$body")
  echo "GitHub answered HTTP $status about the token. Its scopes: ${scopes:-none listed}."
  if [ -n "$login" ] && [ "${login,,}" = "${GHCR_USER,,}" ]; then
    echo "It belongs to $GHCR_USER, as expected."
  elif [ -n "$login" ]; then
    echo "::warning::The token belongs to another account than $GHCR_USER. That account needs the Epic link, and its name goes in the variable EPIC_GHCR_USER."
  fi
  if [ "$status" = 200 ] && [[ ! ", $scopes," =~ ,\ (read|write):packages, ]]; then
    echo "::error::The token doesn't have read:packages. Make a new classic token with only that ticked, and replace the secret."
  fi
}
answer=$(curl --silent --show-error --user "$GHCR_USER:$GHCR_TOKEN" \
  "https://ghcr.io/token?service=ghcr.io&scope=repository:$name:pull")
pass=$(jq --raw-output '.token // empty' <<< "$answer")
if [ -z "$pass" ]; then
  echo "::error::GitHub refused the token for $GHCR_USER. It has to be a classic token with read:packages that hasn't expired."
  exit 1
fi
echo "::add-mask::$pass"

status=$(curl --silent --output /dev/null --write-out '%{http_code}' --head \
  --header "Authorization: Bearer $pass" \
  --header "Accept: application/vnd.oci.image.index.v1+json, application/vnd.oci.image.manifest.v1+json, application/vnd.docker.distribution.manifest.list.v2+json, application/vnd.docker.distribution.manifest.v2+json" \
  "https://ghcr.io/v2/$name/manifests/$IMAGE_TAG")

case "$status" in
  200)
    echo "$IMAGE:$IMAGE_TAG is there and readable."
    ;;
  401 | 403)
    describe_token
    echo "ghcr.io says: $(curl --silent --header "Authorization: Bearer $pass" \
      "https://ghcr.io/v2/$name/manifests/$IMAGE_TAG" | jq --compact-output '.errors // empty' 2> /dev/null || true)"
    echo "::error::This token can't read Epic's image (HTTP $status). The token's GitHub account has to be linked to Epic Games and has to have accepted the EpicGames invitation on GitHub."
    exit 1
    ;;
  404)
    echo "::error::There's no image tagged $IMAGE_TAG. The newest slim tags are listed below."
    next="/v2/$name/tags/list?n=1000"
    while [ -n "$next" ]; do
      headers=$(mktemp)
      curl --silent --dump-header "$headers" --header "Authorization: Bearer $pass" "https://ghcr.io$next" \
        | jq --raw-output '.tags[]? | select(startswith("dev-slim-5."))'
      next=$(sed --quiet --regexp-extended 's/^[Ll]ink: <([^>]+)>.*/\1/p' "$headers" | tr --delete '\r')
    done | sort --version-sort | tail --lines 15
    exit 1
    ;;
  *)
    echo "::error::ghcr.io answered HTTP $status for $IMAGE:$IMAGE_TAG."
    exit 1
    ;;
esac
