---
name: release
description: Prepare a DCCL release (or prerelease) up to the point of tagging - check CI and ABI, bump version.txt and the tarball date, commit "Release X.Y.Z", draft the GitHub release notes and the openocean-build debian/changelog entry. The maintainer signs and pushes the tag. Use when asked to make, cut or prepare a DCCL release.
argument-hint: "[version, e.g. 5.2.0 or 5.2.0~rc1]"
---

# DCCL release

Follows https://github.com/GobySoft/dccl/wiki/Release-checklist and the packaging in
https://github.com/openocean-software/openocean-build (`projects/dccl/`).

**Never create, sign or push the release tag, and never publish the GitHub release.** The
maintainer signs the tag with their GPG key (openocean-build only builds tags signed by a key in
`projects/dccl/maintainers.yaml`). Stop at each "Maintainer" step and hand over the exact
commands.

## Versions and tags

| version.txt / Debian | Tag | openocean-build channel |
|---|---|---|
| `5.2.0` | `5.2.0` | release |
| `5.2.0~rc1` (also `~alphaN`, `~betaN`) | `5.2.0_rc1` | beta |

- Tags are bare versions, `~` becomes `_`. Tags are annotated, signed, message `Release X.Y.Z`.
- SOVERSION is `MAJOR.MINOR` (derived in `CMakeLists.txt`; nothing to edit). A patch release must
  keep the ABI of its series; an ABI break needs a new minor version.
- The release branch is the series branch (currently `5.0`, the default branch).

## 1. Pick the version and check the branch

1. `git fetch origin --tags --force` and check out the up-to-date release branch with a clean tree.
2. Last release: `git describe --tags --abbrev=0 --exclude "3.*"`. Changes since:
   `git log --oneline <last>..HEAD`.
3. Version: use the argument if given. Otherwise propose one and confirm with the user:
   - `version.txt` already ahead of the last tag (bumped for an ABI break) → that version.
   - Otherwise a patch bump, unless the changes call for a minor (new features / ABI change).
4. Open pull requests into the branch:
   `gh api "repos/GobySoft/dccl/pulls?state=open&base=<branch>&per_page=100" --jq '.[] | "#\(.number) \(.title)"'`.
   List them and ask which (if any) must be merged first. Don't merge them yourself.

## 2. Check build, tests and ABI

1. CI on the branch head: `gh api repos/GobySoft/dccl/commits/<sha>/status` (CircleCI) and
   `.../commits/<sha>/check-runs`. Everything must be green; report anything pending or failed.
2. Build and run the unit tests locally if the toolchain is available
   (`DCCL_CMAKE_FLAGS="-Denable_testing=ON" ./build.sh -j$(nproc)`, then
   `ctest --test-dir build --output-on-failure`); say so if it isn't.
3. For a patch release: `scripts/abi_check.sh` (needs `abidiff`) must exit 0. CircleCI's
   `amd64-resolute-abi-check` also runs on the tag, and `release-upload` won't run without it.

Stop and report if anything fails.

## 3. Bump the version

1. `version.txt`: the new version (with `~` for a prerelease).
2. `CMakeLists.txt`: the release-tarball date, `set(DCCL_VERSION_DATE "YYYY.MM.DD")` in the
   `else()` branch of the "Compiling from release tarball" block, to today's date.
3. Configure once (`cmake -S . -B build`) and check it reports the new version.
4. Commit only those two files: `Release X.Y.Z` (no other text, matching earlier releases).

Where the commit goes:
- **Local session, user can push the release branch:** commit on the release branch and don't push.
  The maintainer pushes it with the tag (step 5).
- **Cloud session (can't push the release branch):** commit on `release-X.Y.Z/<branch>`, push it,
  and offer a PR into the release branch titled `Release X.Y.Z`. The maintainer merges it in
  GitHub's web UI; the tag goes on that PR's `merge_commit_sha`
  (`gh api repos/GobySoft/dccl/pulls/<n> --jq .merge_commit_sha`).

## 4. Draft the release notes

Write `release-notes-X.Y.Z.md` to the scratchpad (not the repo), in the style of earlier releases
(`gh api repos/GobySoft/dccl/releases?per_page=3`):

- Hand-written sections first, grouped by topic, **starting with `## Features`**, then as needed
  `## ABI and SOVERSION`, `## Security`, `## Bugs`, `## Build`, `## Packaging`,
  `## Documentation`, `## Testing`: what changed for users, one short paragraph each. Call out
  ABI/SOVERSION changes and anything needing action from users.
- Then `## What's Changed`: one line per merged PR since the last tag,
  `* <title> by @<author> in https://github.com/GobySoft/dccl/pull/<n>`
  (PR numbers from the `(#N)` in the squash-merge subjects; authors from
  `gh api repos/GobySoft/dccl/pulls/<n> --jq .user.login`).
- Last line: `**Full Changelog**: https://github.com/GobySoft/dccl/compare/<last>...<tag>`

Show the notes to the user.

## 5. Maintainer: sign and push the tag

Hand over these, filled in with the release commit's **full hash** (never a branch name such as
`origin/5.0`, which may be stale in the maintainer's clone):

```bash
git fetch origin <branch>
git tag -s <tag> -m "Release X.Y.Z" <full hash of the release commit>
git push origin <tag>
```

(For a release commit made locally on the release branch and not yet pushed, also push the branch:
`git push origin <branch> <tag>`.)

Then wait for the user to say the tag is pushed. Verify with
`gh api repos/GobySoft/dccl/git/ref/tags/<tag>` and check it points at the release commit and is a
signed annotated tag (`gh api repos/GobySoft/dccl/git/tags/<tag-object-sha> --jq .verification`).

If it points anywhere else, stop at once: cancel the tag's CircleCI pipeline before
`release-upload` reaches the PPA (which won't take a second upload of the same version), and have
the maintainer delete the tag (`git push origin :refs/tags/<tag>`) and re-sign it on the right hash.

## 6. GitHub release (draft)

Once the tag exists, offer to create a **draft** release from the notes:

```bash
gh api repos/GobySoft/dccl/releases -f tag_name=<tag> -f name="Release X.Y.Z" \
  -F draft=true -F prerelease=<true for ~alpha/~beta/~rc> -F body=@<notes file>
```

Give the user the draft's `html_url`; they review and publish it.

A cloud session can't create or edit releases or security advisories (the GitHub proxy returns
403). There, send the notes file to the user to paste into "Draft a new release", and list the
advisory edits for them to make.

## 6a. Security advisories

For each advisory that this release fully fixes, the maintainer sets **Patched versions** to the
new version (affected range unchanged). Leave an advisory that's only partly fixed unpatched and
add a status note to its description instead.

## 7. openocean-build packaging

In `openocean-software/openocean-build` (default branch `main`), `projects/dccl/debian/`. Merging a
`debian/changelog` change to `main` starts `release.yml`, which fetches the signed tag, builds every
target and waits for approval in the `release` environment. So the PR must merge **after** the tag
is pushed; it can be opened earlier as a draft.

1. Prepend a `debian/changelog` entry (distribution always `trixie`, maintainer as in the previous
   entry, RFC 2822 date):

   ```
   dccl (X.Y.Z-1) trixie; urgency=medium

     * New upstream release X.Y.Z.
     * <packaging changes, if any>

    -- Toby Schneider <toby@gobysoft.org>  <date -R>
   ```

   Prereleases use the Debian version, e.g. `5.2.0~rc1-1`.
2. New minor version (new SONAME `libdccl.so.MAJOR.MINOR`): the library package
   `libdcclMAJOR.MINOR` in `debian/control` (and the `Depends` of `libdccl5-dev` and
   `python3-dccl5`) and its `.install` file must carry the new name. Usually already done when the
   default branch moved to the new SONAME; check, and add a `Replaces` for the previous package if
   files moved between them.
3. Review `debian/rules`, `debian/patches/` and the previous changelog entries for workarounds of
   upstream bugs that this release fixes, and remove them (e.g. a skipped test).
4. Check locally if possible: `ci/project-config dccl release-tag` gives the expected tag.
5. Push to a branch named `dccl-X.Y.Z` (attach the repository with push access first if needed) and
   open a PR titled `Release dccl X.Y.Z`, as a draft if the tag isn't pushed yet.

Remind the user that after merging they must approve the waiting `release` environment job in
openocean-build's Actions, and that CircleCI's `release-upload` publishes to the GobySoft PPA from
the tag.

## Checklist to report at the end

- [ ] Open PRs reviewed
- [ ] CI green, ABI check passed (patch releases)
- [ ] `version.txt` and tarball date bumped, `Release X.Y.Z` committed
- [ ] Tag signed and pushed (maintainer)
- [ ] GitHub release drafted → published (maintainer)
- [ ] Fixed security advisories marked patched (maintainer)
- [ ] openocean-build changelog PR merged → `release` environment approved (maintainer)
- [ ] CircleCI `release-upload` succeeded
