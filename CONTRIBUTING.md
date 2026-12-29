# RAMBLE • Git Flow

Use `./flow.cmd config list` on Windows. The launcher passes the classic `.gitflow` policy to Git Flow Next for this invocation. For other shells use `git -c include.path="$PWD/.gitflow" flow config list`.

`main` holds approved production releases. Integrate tested `feature/*` work into `develop`. Cut `release/*` from `develop`, merge approved releases into `main` and back into `develop`. Start `hotfix/*` from `main` and integrate both ways. Publish only by explicit authorization.

Bootstrap: the private repository started empty on `feature/ramble-core`. Establish the first snapshot only after local candidate checks and owner authorization. Anchor `develop` at that snapshot and start candidate stabilization. Create `main` at the first approved production release. Do not initialize a separate history for the speech engine. Release automation belongs to a later, hardware-qualified milestone.
