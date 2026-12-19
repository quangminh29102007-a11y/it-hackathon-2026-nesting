# Git & GitHub guide (push the solver and run it on GitHub)

## 0. One-time setup

```bash
# install: Windows -> https://git-scm.com (includes Git Bash + Credential Manager)
#          macOS   -> xcode-select --install
#          Ubuntu  -> sudo apt install git build-essential cmake
git config --global user.name  "Your Name"
git config --global user.email "you@example.com"
git config --global init.defaultBranch main
```

## 1. Create the repository on GitHub (web)

1. https://github.com/new
2. Name: `it-hackathon-2026-nesting`
3. **Public** (rules: own code reused in the final must be public before 26/12 and declared)
4. Do **not** tick "Add a README" (the project already has one) → **Create repository**

## 2. First push (from the unzipped project folder)

```bash
cd it-hackathon-2026-nesting
git init
git add .
git commit -m "C++ nesting solver: BLF raster + tiles + exact validator"
git branch -M main
git remote add origin https://github.com/<your-user>/it-hackathon-2026-nesting.git
git push -u origin main
```

Sign-in: Git for Windows / macOS opens a browser window (Git Credential Manager).
On Linux the easiest is GitHub CLI: `gh auth login` then push again.
GitHub no longer accepts your account password on the command line.

## 3. Use it on GitHub (no local install needed)

- Every push runs **Actions → build-solve-validate**:
  builds (make + CMake) → solves the statement example and a circles/concave sample → downloads the
  official dataset → solves N files → **fails if any answer is invalid**.
- Open **Actions → latest run**:
  - **Summary** tab: results table (n, waste, utilization, seconds per file).
  - **Artifacts → results**: download outputs (`*.out.json`) and pictures (`*.svg`, open in a browser).
- Run on demand with more files: **Actions → build-solve-validate → Run workflow** → set
  `files` (e.g. 50) and `seconds` (e.g. 60).

## 4. Use it on any computer

```bash
git clone https://github.com/<your-user>/it-hackathon-2026-nesting.git
cd it-hackathon-2026-nesting
make                                   # or: cmake -S . -B build && cmake --build build
./nester samples/example_statement.json out.json --time 10 --svg out.svg
./validate samples/example_statement.json out.json
bash scripts/get_dataset.sh data            # official 1000 inputs
bash scripts/run_all.sh data/train results 30 20   # 20 files, 30 s each, CSV summary
```

Windows: use **WSL** (Ubuntu) or **MSYS2** (`pacman -S mingw-w64-ucrt-x86_64-gcc make`), or open the folder
in Visual Studio (CMake project).

## 5. Daily team workflow

```bash
git pull                       # get teammates' work first
git switch -c feat/pair-clusters   # one branch per feature
# ... edit code ...
make && bash scripts/run_all.sh data/train results 20 10   # check nothing became invalid
git add -A
git commit -m "Add 180-degree pair clusters"
git push -u origin feat/pair-clusters
# GitHub -> "Compare & pull request" -> review -> Merge
```

Useful: `git status`, `git log --oneline -10`, `git diff`, `git restore <file>` (undo local edits).

## 6. Tags (the graded version)

```bash
git tag -a v1.0-qualifier -m "Qualifying round submission"
git push origin v1.0-qualifier
```

Rules: **the tag at the deadline is the official version**; commits after it are ignored.

## 7. Final round (26–27/12) checklist

- [ ] This repo is **public before 26/12** and listed in the AI/third-party declaration (`docs/AI_USAGE.md`).
- [ ] After the final task is announced: **create a NEW repo** (rules), give the organisers read access
      (public, or Settings → Collaborators).
- [ ] Bring the qualifier code in as a declared dependency, e.g.
      `git submodule add https://github.com/<you>/it-hackathon-2026-nesting.git base`
      (or copy it with a commit message "import declared pre-contest code vX").
- [ ] **Commit at least every 2 hours** (set a phone alarm).
- [ ] README with install/run steps, slides ≤ 12 pages, demo video ≤ 3 min.
- [ ] Tag before **11:15 27/12**.
