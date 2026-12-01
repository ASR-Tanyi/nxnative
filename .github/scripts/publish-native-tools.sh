#!/usr/bin/env bash
set -euo pipefail
branch=$GITHUB_REF_NAME
export GH_REPO="$GITHUB_REPOSITORY"
[[ "$branch" =~ ^mac15(-[a-zA-Z0-9._-]+)?$ ]]
tag="native-tools-$branch-$GITHUB_SHA"
assets="$RUNNER_TEMP/tools"
published="$RUNNER_TEMP/published"
mkdir -p "$published"
files=(dmsh_xlate nx_extract spirv-cross SHA256SUMS)
(cd "$assets" && sha256sum --strict --check SHA256SUMS)

# Keep published releases immutable. A retry may finish an interrupted draft.
if ! draft=$(gh release view "$tag" --json isDraft --jq .isDraft); then
    gh release create "$tag" --draft --target "$GITHUB_SHA" --title "$tag" \
        --notes "Universal macOS tools built from $GITHUB_SHA on $branch. SHA256SUMS covers all three executables."
    draft=true
fi
if [[ "$draft" == true ]]; then
    (cd "$assets" && gh release upload "$tag" "${files[@]}" --clobber)
    gh release edit "$tag" --draft=false --latest=false
fi
[[ "$(gh api "repos/$GITHUB_REPOSITORY/commits/$tag" --jq .sha)" == "$GITHUB_SHA" ]]
gh release download "$tag" --dir "$published" --pattern dmsh_xlate --pattern nx_extract --pattern spirv-cross --pattern SHA256SUMS
if [[ "$draft" == true ]]; then cmp "$assets/SHA256SUMS" "$published/SHA256SUMS"; fi

# An unrelated commit during the macOS build can take this pin. A newer tool
# change has its own run. Never replace a published branch tip by force.
inputs=(.github/workflows/native-tools.yml .github/scripts/publish-native-tools.sh
        dm/tools/native_release.py dm/tools/native_tools.sh dm/tools/nx_extract
        dm/gfx/tools/dmsh_xlate dm/third_party/ryujinx dm/gfx/tools/spirv_cross_bin dm/gfx/tools/dmsh_chain.py)
for attempt in 1 2 3; do
    git fetch --no-tags --depth=1 origin "refs/heads/$branch"
    if ! git diff --quiet "$GITHUB_SHA" FETCH_HEAD -- "${inputs[@]}"; then
        echo "A newer tool revision on $branch will publish its own pin."
        exit 0
    fi
    git switch --detach FETCH_HEAD
    python3 dm/tools/native_release.py pin "$GITHUB_REPOSITORY" "$tag" "$published"
    git add dm/tools/native_tools.lock.json dm/gfx/tools/dmsh_chain.lock dm/gfx/nvn/dmsh_chain.h
    if git diff --cached --quiet; then exit 0; fi
    git -c user.name='github-actions[bot]' -c user.email='41898282+github-actions[bot]@users.noreply.github.com' \
        commit -m "tools/release: pin $tag"
    if git push origin "HEAD:refs/heads/$branch"; then exit 0; fi
done
echo "Could not publish the pin on $branch for $tag" >&2
exit 1
