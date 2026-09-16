# BRIEFING — 2026-09-16T16:16:15Z

## Mission
Lead the Multi-agent Hardware & Firmware QA Audit Team to audit and certify the Micromouse robot hardware and firmware architecture before and after redesign for 100% operational viability, thermal safety, and compliance with UET contest rules.

## 🔒 My Identity
- Archetype: orchestrator
- Roles: orchestrator, user_liaison, human_reporter, successor
- Working directory: D:\Project\Micromouse\.agents\orchestrator_1
- Original parent: Sentinel
- Original parent conversation ID: a986606a-127d-4470-9020-400fda6e9f94

## 🔒 My Workflow
- **Pattern**: Project
- **Scope document**: D:\Project\Micromouse\.agents\orchestrator_1\plan.md
1. **Decompose**: Decompose into Survey, Milestone 1 (Pre-Redesign Baseline Audit), Milestone 2 (Redesign Specification & Constraints Architecture), Milestone 3 (Post-Redesign Verification & DRC Sign-Off), Milestone 4 (E2E Integration & Contest Readiness Certification).
2. **Dispatch & Execute**:
   - **Direct (iteration loop)**: For each milestone, Explorer(s) -> Worker -> Reviewer(s) -> Challenger(s) -> Forensic Auditor -> Gate.
3. **On failure** (in this order):
   - Retry: nudge stuck agent or re-send task
   - Replace: spawn fresh agent with partial progress
   - Skip: proceed without (only if non-critical, never skip auditor)
   - Redistribute: split stuck agent's remaining work
   - Redesign: re-partition decomposition
   - Escalate: report to parent
4. **Succession**: Self-succeed at 16 spawns or context limit.
- **Work items**:
  1. Survey: Repository & Architecture Mapping [in-progress]
  2. M1: Pre-Redesign Baseline Audit (Kiểm định hiện trạng bản gốc) [pending]
  3. M2: Redesign Specification & Constraints Architecture (Đặc tả thiết kế cải tạo chuẩn) [pending]
  4. M3: Post-Redesign Verification & DRC Sign-Off (Nghiệm thu bản cải tạo sau hoàn thiện) [pending]
  5. M4: Final Certification & E2E Contest Readiness Sign-Off [pending]
- **Current phase**: 0 (Survey)
- **Current focus**: Surveying project structure and reference assets

## 🔒 Key Constraints
- NEVER write, modify, or create source code files directly.
- NEVER run build/test commands yourself — require workers to do so.
- NEVER investigate or explore the problem at the code level — dispatch Explorers for technical investigation.
- You MAY use file-editing tools ONLY for metadata/state files (.md) in your .agents/ folder.
- If a Forensic Auditor reports INTEGRITY VIOLATION, milestone fails unconditionally.
- Never reuse a subagent after it has delivered its handoff — always spawn fresh.
- CodeGraph MCP tool primary for code exploration when index exists.
- Ponytail principles for minimal, robust fixes and architectures.

## Current Parent
- Conversation ID: a986606a-127d-4470-9020-400fda6e9f94
- Updated: 2026-09-16T15:55:00Z

## Key Decisions Made
- Selected Project Pattern with 3 Survey Explorers.
- Replaced Explorer 2 with Gen 2 due to upstream 503 capacity error.
- Replaced Explorer 1 with Gen 2 due to upstream 503 capacity error.

## Team Roster
| Agent | Type | Work Item | Status | Conv ID |
|-------|------|-----------|--------|---------|
| explorer_survey_1 | teamwork_preview_explorer | Hardware Architecture Survey | failed (503) | a734dbb8-3f08-43eb-9c83-b595c9d3f783 |
| explorer_survey_1_gen2 | teamwork_preview_explorer | Hardware Architecture Survey | running | c4442d6f-bd33-41f5-b033-a446fdf814af |
| explorer_survey_2 | teamwork_preview_explorer | Firmware Architecture Survey | failed (503) | c16fdb85-1ee0-4666-8cee-f9b4c0f85e31 |
| explorer_survey_2_gen2 | teamwork_preview_explorer | Firmware Architecture Survey | running | 54584af8-e9a0-492b-99ca-d0582c56c2c7 |
| explorer_survey_3 | teamwork_preview_explorer | System Constraints & Spec Survey | running | 34fbef61-9885-4618-9569-f6847a650b85 |

## Succession Status
- Succession required: no
- Spawn count: 5 / 16
- Pending subagents: c4442d6f-bd33-41f5-b033-a446fdf814af, 54584af8-e9a0-492b-99ca-d0582c56c2c7, 34fbef61-9885-4618-9569-f6847a650b85
- Predecessor: none
- Successor: not yet spawned

## Active Timers
- Heartbeat cron: c45caf91-dd0a-4abd-91cb-dd62cd64c45f/task-20 (*/10 * * * *)
- Safety timer: none
- On succession: kill all timers before spawning successor
- On context truncation: run manage_task(Action="list") — re-create if missing

## Artifact Index
- D:\Project\Micromouse\.agents\ORIGINAL_REQUEST.md — Authoritative user requirements
- D:\Project\Micromouse\.agents\orchestrator_1\DISPATCH.md — Incoming dispatches
- D:\Project\Micromouse\.agents\orchestrator_1\BRIEFING.md — Working memory and status
- D:\Project\Micromouse\.agents\orchestrator_1\plan.md — Project plan and architecture
- D:\Project\Micromouse\.agents\orchestrator_1\progress.md — Liveness heartbeat and milestone ledger
