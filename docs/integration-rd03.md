# RD-03 — Lab × GitHub integration

Status: draft / preview only. Issue #10. No Lab external endpoint or credential is assumed.

## Ownership
Lab owns requirements, procurement, physical measurements and acceptance. GitHub owns issue development status, commits and release metadata. Closing an issue must never mark physical acceptance or overwrite Lab task completion. Requirement IDs are stable and scoped to the MVP phase.

## Phase 1 — preview, then actual sync
- Explicit mapping in integration/issue-map.json (MVP-02, ten issue IDs).
- Python preview reads only public issue metadata, validates identity, fails closed on missing/mismatched records, emits deterministic JSON. No issue body, private data, tokens, or Lab mutations.
- GitHub Actions unit tests on PR; after review and merge, issue events/manual dispatch can generate preview artifacts. Public API rate limits and network failures may block a run; rerun after resolution.
- Release metadata sync is a later increment, not implemented here.
- Real write adapter requires confirmed external HTTPS Lab API, authentication, scope, supported fields, version/concurrency semantics and sandbox. Do not embed credentials in code or put them in chat. Use restricted Secrets only after confirmation; no secret-bearing PR/fork execution.
- Write a separate development-state field if supported, or a clearly scoped metadata record, never acceptance/done. Compare before writing, use idempotency key and revision checks where supported, redact logs, retry transient errors with bounded backoff, surface failures and keep an audit trail. Do not overwrite Lab notes or user changes. Test dry-run, staging write and rollback before live activation.

## Phase 2 — firmware CI
Requires migrated and reviewed source, pinned toolchain and dependencies, board and partition config. Compile and record flash/RAM; a green build is not hardware acceptance.

## Phase 3 — evidence
Link test IDs, firmware SHA, parameter revisions and verified non-sensitive summaries. No purchase data or unreviewed private experiments in public GitHub.

## Acceptance
Mapping and preview tests pass; workflow run confirmed; real API and authorization verified; closed/reopened events map correctly and replay is idempotent; auth failure, conflicts and rate limits fail safely; physical acceptance stays unchanged. Until real integration tested, RD-03 remains open.
