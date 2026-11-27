# Firmware releases

Push a version tag such as `v1.2.3` to publish firmware through GitHub Actions. The workflow builds from the tagged commit. [Create Release workflow](.github/workflows/release.yml)

## Tag a release

1. Add release notes as `[Patch]` or `[Minor]` bullets under `[UNRELEASED]` and merge them to `main`. If a changelog PR is open for the previous stable release, merge it before choosing the commit to tag. The workflow checks that the tagged changelog includes the previous stable version. [Changelog](CHANGELOG.md)
2. Choose the commit on `main` that contains the release changes and notes. Wait for successful push runs of both `build` and `pre_commit` on that exact commit. [Build workflow](.github/workflows/build.yml) · [Pre-commit workflow](.github/workflows/pre-commit.yml)
3. Replace `COMMIT_SHA` with the verified commit and `v1.2.3` with the version to publish. Use a tag such as `v1.2.3-rc.1` for a release candidate.

```sh
git fetch origin main
git tag -a v1.2.3 COMMIT_SHA -m "Release v1.2.3"
git push origin refs/tags/v1.2.3
```

## Verify the release

Watch **Create Release** in GitHub Actions. The workflow prepares a version entry using the tag, the run's UTC date, and the tagged commit's `[UNRELEASED]` notes. If the tagged changelog already has an entry for that version, the workflow uses the existing entry. Once both firmware profiles build and the release is published, check the notes and both assets on the release page. [GitHub Actions](https://github.com/phofmeier/EbbFlowControl/actions/workflows/release.yml) · [GitHub Releases](https://github.com/phofmeier/EbbFlowControl/releases)

| Asset | Purpose |
| --- | --- |
| `EbbFlowControl.bin` | Main app image for OTA updates |
| `FactoryBuildFiles.zip` | Factory app, flash arguments, required binaries, and setup QR codes for first-time USB flashing |

## Merge the changelog pull request

After a stable release, **Create Release** opens a PR named **Record release &lt;version&gt; in changelog** if the version still needs to be recorded. Review that it moves the published notes into a dated version section and keeps entries added after the tag under `[UNRELEASED]`. If GitHub asks you to approve the PR's workflow runs, approve them from the PR page. Merge the PR once its required checks pass. [Changelog helper](scripts/release_changelog.py) · [GitHub workflow approvals](https://docs.github.com/en/actions/concepts/security/github_token#when-github_token-triggers-workflow-runs)

Release candidates publish their notes on GitHub and keep the entries under `[UNRELEASED]` for the stable release.

## Recover from a failed run

- **Required CI run missing.** Check the build and pre-commit push runs for the tagged commit. After both pass, rerun **Create Release** for the same tag. If a fix changes the commit, select a new release tag for the fixed commit after CI passes.
- **Previous stable version missing from the tagged changelog.** Merge its changelog PR and choose a commit that includes it and has passed CI. Use a new release tag for that commit.
- **Changelog rollover failed after publication.** If a tagged entry changed on `main`, open a changelog PR that records the published text in the dated section and keeps entries for the next release under `[UNRELEASED]`. If GitHub rejected pull request creation, check whether the repository allows GitHub Actions to create pull requests and rerun the failed job. [GitHub Actions settings](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/enabling-features-for-your-repository/managing-github-actions-settings-for-a-repository#preventing-github-actions-from-creating-or-approving-pull-requests)
