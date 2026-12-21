#!/bin/zsh
# tools/sync_upstream.sh [mirror folder]
# Brings Reflux Player's new commits into this repository.
# Upstream uses SHA-256 object IDs and GitHub repositories like this one use SHA-1, so git cannot fetch across them;
# instead, the new upstream commits are taken from a local SHA-256 mirror as patches and applied with git am.
# UPSTREAM_COMMIT holds the last upstream commit already brought in.
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"
M="${1:-$R/../reflux-player-upstream}"
[[ -d "$M/.git" ]] || git clone https://github.com/Hector6729/reflux-player.git "$M"
[[ -z "$(git -C "$R" status --porcelain)" ]] || { echo "commit or stash your changes first"; exit 1; }
git -C "$M" pull -q --ff-only
FROM=$(cat "$R/UPSTREAM_COMMIT"); TO=$(git -C "$M" rev-parse HEAD)
[[ "$FROM" != "$TO" ]] || { echo "already up to date with upstream ${TO:0:7}"; exit 0; }
echo "upstream commits to bring in:"; git -C "$M" log --oneline "$FROM..$TO"
git -C "$M" format-patch --stdout "$FROM..$TO" | git -C "$R" am -3 --committer-date-is-author-date
echo "$TO" > "$R/UPSTREAM_COMMIT"; git -C "$R" commit -qm "Sync upstream Reflux Player to ${TO:0:7}" -- UPSTREAM_COMMIT
echo "done: now at upstream ${TO:0:7}"
