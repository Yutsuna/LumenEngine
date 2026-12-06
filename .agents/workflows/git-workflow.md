# Git workflow rules

## PR title is a hard gate

Every PR title must match (validated by
`.github/workflows/CheckPullRequest.yml` → `Scripts/CI/CheckPullRequest.py`,
regex in `Scripts/CI/GitHub/Configuration.py`):

```
<PRType>(<PRScope>): #<IssueNumber> <Description>
Example: Feat(AppCore): #142 Add SDL3 window support
```

- `PRType` ∈ `Chore | Fix | Feat | Refactor | CI | Test | Style | Story | Epic | Theme | BREAKING`
  (capitalised exactly; `feat:` fails).
- `PRScope` = a top-level directory under `Source/` (auto-discovered at
  validation time, so `Renderer`, `RHI`, … are valid even as WIP modules)
  or `Lumen`.
- The `#<number>` must reference a **real Issue** of this repo — PR numbers
  are rejected (`Not an issue` if it points at a PR).
- `Description` must start with an uppercase letter.
- CI (`name: CI` in `.github/workflows/Ci.yml`, jobs `Build Linux` :17 and
  `Build Windows` :56) runs on every `push` to `main` and, for PRs, only
  after the PR Title Check workflow succeeds. The guard is
  `github.event_name == 'push' || github.event.workflow_run.conclusion == 'success'`
  (`Ci.yml:20,59`, one per job): a bad PR title blocks PR-triggered CI but
  not a push build.

## Commit style

Recent history mostly uses `Type(Scope): Description` without the issue
number, using the PR vocabulary above plus `Docs`/`Build` (which PR titles do
not accept). Examples:

```
Refactor(Scene): Keep internal payloads unexported
Test(Scene): Add ActorMailbox Push & Registry Dead Letter tests
```

Align commits with the module being touched.

## Branches

- Base branch is `main`.
