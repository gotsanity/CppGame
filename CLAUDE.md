## Agent skills

### Issue tracker

Issues and specs are tracked as GitHub Issues on gotsanity/CppGame (via the `gh` CLI). See `docs/agents/issue-tracker.md`.

### Triage labels

Default five-role vocabulary: needs-triage, needs-info, ready-for-agent, ready-for-human, wontfix. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: one `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.

## Working model: orchestrator

The plan is GitHub issue #1 (spec) with 26 sub-issue tickets, #2-#27 (ticket NN = issue #NN+1). Each ticket lists its blockers as native GitHub issue dependencies and in a "Blocked by" section.

The main session acts as an **orchestrator**, not an implementer:

- **Work the frontier, as parallel as possible.** The frontier is every open sub-issue of #1 with no open blockers and no assignee (`gh api repos/gotsanity/CppGame/issues/<n>` -> `issue_dependencies_summary.blocked_by == 0`). Dispatch **every** frontier ticket at once, one subagent per ticket, each with `isolation: "worktree"` on its own branch (`ticket/<issue>-<slug>`). Don't let one ticket wait for another unless a blocking edge says so.
- **Brief each subagent fully.** Give it the ticket number to read (`gh issue view <n>`), the spec (#1), the two test seams (the `Game` facade; `FloorGenerator` for map guarantees), TDD for rules code, the strict build flags (`/std:c++20 /W4 /permissive- /WX`, x64), and the rule that DungeonCore has no Win32 headers. It must build, run all tests, push its branch and open a PR that says `Closes #<n>`.
- **Orchestrator duties.** Claim tickets (`gh issue edit <n> --add-assignee @me`), review each PR against its acceptance criteria and the spec, send fixes back to the subagent, and sequence merges so parallel branches touching shared code (e.g. the `Game` facade) rebase cleanly. Ask the user before merging unless they've authorised merging for the session. After each merge, recompute the frontier and dispatch the newly unblocked tickets straight away.
- **Ticket 01 (#2), the walking skeleton, is the only starting frontier.** Once it merges, #3, #4, #5 and #6 open up in parallel.
- Don't edit or close #1.
