#!/usr/bin/env bash
# Checks in seconds that the token can read Epic's image and that the tag exists, before
# anything slow starts. Needs GHCR_USER, GHCR_TOKEN, IMAGE and IMAGE_TAG.
set -euo pipefail

if [ -z "${GHCR_TOKEN:-}" ]; then
  echo "::error::The secret EPIC_GHCR_TOKEN isn't set. docs/unreal-builds.md has the steps."
  exit 1
fi

name="${IMAGE#ghcr.io/}"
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
    echo "::error::$GHCR_USER can't read Epic's image (HTTP $status). Link the account to Epic Games and accept the EpicGames invitation on GitHub."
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
