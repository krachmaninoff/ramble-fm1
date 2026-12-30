# RAMBLE • Git Flow

Use `./flow.cmd config list` on Windows. The launcher passes the classic `.gitflow` policy to Git Flow Next for this invocation. For other shells use `git -c include.path="$PWD/.gitflow" flow config list`.

`main` holds approved production releases. Integrate tested `feature/*` work into `develop`. Cut `release/*` from `develop`, merge approved releases into `main` and back into `develop`. Start `hotfix/*` from `main` and integrate both ways. Publish only by explicit authorization.

## Signed FM-1 releases

The owner publishes by pushing a **new stable `vMAJOR.MINOR.PATCH` tag** at the current GitHub `main` tip. Push `main` first. The tag supplies the release version, including the boot screen and USB firmware text. Ordinary local builds use `VERSION`. The original `v1.0.0` and its files in `firmware/` are historical; never move that tag.

Rehearse from the repository root with Git, Node.js, Python 3.12+ and `uv`. Substitute the intended tag in both commands. Start with no `build/release/` directory; move any previous rehearsal output aside first.

```sh
uv run --no-project --with pillow==13.0.0 --with ziglang==0.15.2 python -B tools/release.py build v1.2.0
uv run --no-project --with pillow==13.0.0 --with ziglang==0.15.2 python -B tools/release.py test v1.2.0
```

These commands build the Session profile from source, run host, board and linked player checks, and validate the single `build/release/RAMBLE-1.2.0.fwsc` with the offline M-Flasher parser. Complete device testing before pushing the tag. A tag push authorizes immediate publication.

Before publishing `main`, check the native card, both printed guides and the versioned demo against the current renderer. The `image`, `cheat` and `video` entries in `fmhub.json` must resolve to the reviewed files in `docs/`. After publication check the installer version, guide and Watch link on [RAMBLE’s Hub page](https://thefirmwarehub.com/firmware/ramble/).

[The Firmware Hub workflow](https://thefirmwarehub.com/kb/#sign) runs the same commands on Ubuntu, using the supplied AC79 SDK and RAMBLE's pinned pi32v2 LLVM. After tests pass, it attests the package and publishes it with `SHA256SUMS`. Verify the downloaded file with GitHub CLI:

```sh
gh attestation verify RAMBLE-1.2.0.fwsc --repo krachmaninoff/ramble-fm1 --signer-workflow zvenson/fm1-build/.github/workflows/build.yml --source-ref refs/tags/v1.2.0
```

Compare its SHA-256 with the tested package. Never replace the attested asset by hand.

## Browser player on GitHub Pages

Run `uv run tools/check.py --browser --linked` then `uv run --no-project --with pillow==13.0.0 python -B tools/pages.py`. Serve only `build/pages/` to preview the public site. The root is the instrument and `session/` is the linked rehearsal. The standalone files in `build/player/` and `build/session/` still work from disk.

The owner selects **Settings → Pages → Source → GitHub Actions** once. Run **Actions → RAMBLE web player → Run workflow** on `main` for the first deployment. A successful RAMBLE release at the current main tip also builds the site. Check the `play` address in `fmhub.json` anonymously, including audio and the Session link, before relying on the Hub button.
