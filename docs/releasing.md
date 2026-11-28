# Releasing

The released `Markus.dll` is the one GitHub Actions builds from the tagged commit, never a local build:
anyone can see which commit and workflow made it, and check it with
`gh attestation verify Markus.dll --repo HasKha/gw2-markus`.

[`.github/workflows/build.yml`](../.github/workflows/build.yml) builds Release and runs the tests on every
push to `main` and every pull request. The DLL from each run is downloadable from the run's page as the
`Markus` artifact. On `main`, a version in the [`VERSION`](../VERSION) file with no tag yet is a
release: the run tags the commit `v<VERSION>` and drafts the release with that DLL attached.

## Making a release

1. Set the new `MAJOR.MINOR.BUILD` in `VERSION`, commit, and push to `main`. Nothing else is pushed:
   the tag is made from that file, and so is the version compiled in, so the two always agree, which
   Nexus needs. Configure refuses anything but three numbers, locally as on CI.
2. When the run under **Actions** is green, open **Releases**. The draft for the new tag is there with
   `Markus.dll` and notes generated from the commits since the last tag. Edit the notes and press
   **Publish release**. Players see nothing until then.

A push that leaves the version alone releases nothing: its tag already exists, on an earlier commit.
Runs on `main` are queued rather than cancelled, so two quick pushes after a bump never leave a tag
without its release.

## When it goes wrong

- **The build or tests failed on the bump**: no tag is made and no release drafted. Fix it on `main`
  without changing the version; the version still has no tag, so the push with the fix releases it.
- **The version is lower than the latest tag**: the run fails, since Nexus would never offer it. Set a
  greater one.
- **A released version needs a fix**: bump the last number in `VERSION`. Moving a tag that is already public changes
  the DLL under players who already have it.
- **A rerun after the draft exists**: re-running the workflow from the Actions page replaces the DLL on
  the release that is already there, since the tag is on that run's commit.
- **A tag pushed by hand** starts no run and drafts nothing. To release that way, delete the tag and let
  the push to `main` make it.

## What CI does not test

The runner has no marker pack corpus ([testing.md](testing.md#the-corpus)). Cases that need one are
excluded by name (`--exclude-regex corpus`), and the ones that skip without it skip. So a green run does
not cover the corpus sweeps. Run the full suite locally before pushing the version bump.
