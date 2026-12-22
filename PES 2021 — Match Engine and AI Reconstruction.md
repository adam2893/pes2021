# PES 2021 — Match Engine and AI Reconstruction: Preliminary Investigation and Proof of Concept

## Context

The primary PES 2021 reconstruction project is currently completing Master League milestone S1b. This investigation is a separate, parallel workstream intended to establish the feasibility, architecture, tooling and methodology for the eventual Match Engine (ME) and AI reconstruction.

I temporarily have increased Claude usage available across two accounts and want to use the next three days productively without interrupting the primary Master League workstream.

## Primary requirement: minimise human involvement

I do not want to spend hundreds of hours manually playing matches, navigating menus, repeating gameplay scenarios or coordinating individual runtime captures.

Automation must be a foundational architectural requirement of the Match Engine project, not an afterthought.

Prioritise building reusable infrastructure that allows agents to independently conduct experiments, collect evidence, reproduce gameplay scenarios and validate reconstructed behaviour.

## 1. Project familiarisation and isolation

Before beginning:

- Read the existing CLAUDE.md, roadmap, project architecture, FINDINGS.md, handoff documents and relevant research.
- Familiarise yourself with the existing Windows IDA database, PS4 reference database, Ghidra resources, query tooling, external reference catalogue and runtime instrumentation.
- Review existing community research, particularly match-state structures, player movement, animation formats and gameplay modifications.
- Reuse existing infrastructure wherever practical.
- Create a dedicated Git worktree and branch for this investigation.
- Do not modify master or interfere with the primary Master League workstream.
- Coordinate access to shared resources, particularly the Windows VM, debugger and IDA databases.

## 2. Match Engine architecture discovery

Investigate and document:

- Top-level match simulation loop.
- Simulation tick frequency and update ordering.
- Match initialisation and teardown.
- Player, ball, team and match-state structures.
- Player movement and locomotion.
- Ball physics and collision handling.
- Player action selection and execution.
- CPU player decision-making.
- Team-level tactical AI.
- Positioning, formations, marking and pressing.
- Passing, shooting, dribbling and tackling.
- Goalkeeper AI.
- Match rules, officiating and restarts.
- Animation selection and its relationship with simulation state.
- RNG ownership and consumption.
- Dependencies between simulation, rendering, animation, audio and input.

Determine whether the simulation can be separated from presentation and executed independently.

Use Windows and PS4 static analysis for cross-platform corroboration where useful. Do not assume equivalent behaviour solely from similar-looking functions.

Produce a preliminary architecture map with function addresses, call relationships, structures, evidence classifications and unresolved questions.

## 3. Automated match execution

Investigate the most reliable methods of running matches with minimal or no human intervention.

Evaluate:

- CPU vs CPU matches.
- Coach mode or equivalent automatic player control.
- Automated exhibition match setup.
- Virtual controller input.
- Scripted keyboard and controller sequences.
- Training-mode scenarios.
- Automatic match restarts.
- Automatic detection of menus, cutscenes, pauses, half-time and full-time.
- Unattended execution of multiple matches.
- Safe acceleration of match execution, where possible without changing simulation behaviour.
- Headless or rendering-independent execution, if technically feasible.

Prefer direct state inspection over OCR and screenshot-based automation wherever reliable memory structures are available.

Do not assume that CPU vs CPU, accelerated simulation or headless execution is possible until verified.

Build a reusable match runner if feasible. It should support safe stops, timeouts, state detection, error reporting and recovery.

## 4. Automated runtime instrumentation

Investigate and build a reusable read-only match-state recorder.

Where available, capture:

- Simulation tick and match clock.
- Player identities and team membership.
- Player positions, orientations, velocities and acceleration.
- Ball position, velocity, spin and possession.
- Current player actions and animation states.
- CPU decisions and decision targets.
- Tactical and formation state.
- Stamina and relevant player attributes.
- Match events.
- RNG state.
- Relevant subsystem inputs and outputs.

Evaluate whether direct memory polling, debugger instrumentation, targeted tracing or a combination is most appropriate.

Avoid collecting excessive data without a defined purpose. Support configurable sampling rates, event-triggered captures and targeted subsystem recording.

Ensure captures include sufficient metadata to establish the executable version, scenario, initial state and provenance.

Reuse the existing project's runtime tooling, including the read-only watcher approach, wherever appropriate.

## 5. Reproducible gameplay experiments

Establish a methodology for repeatable experiments without requiring me to manually reproduce gameplay actions.

Investigate:

- Deterministic or near-deterministic replay.
- Capturing and restoring initial simulation state.
- Replaying identical controller inputs.
- Tracking and controlling RNG where appropriate.
- Isolating individual gameplay variables.
- Automatically comparing repeated runs.
- Distinguishing simulation divergence from presentation differences.

Potential initial scenarios include:

- Straight-line player acceleration.
- Sprinting and deceleration.
- Turning and directional changes.
- Unopposed ball movement.
- Passing and shooting.
- Free kicks.
- One-on-one defensive situations.
- Goalkeeper positioning.

Select scenarios according to evidence availability, reproducibility and information gain rather than attempting all of them.

## 6. Function-level reconstruction and testing

Investigate whether individual Match Engine functions or bounded subsystems can be isolated and tested independently of the complete game.

Evaluate:

- Capturing original function inputs and outputs.
- Identifying required object state and dependencies.
- Building independent test harnesses.
- Replaying captured inputs.
- Comparing reconstructed outputs against original executable results.
- Automating large numbers of differential tests.

Consider direct execution of isolated original functions only if technically practical and consistent with the project's established methodology.

Do not make function-level execution a prerequisite if another reliable validation method is available.

## 7. Executable proof of concept

After the initial architecture investigation, select one bounded and technically meaningful Match Engine subsystem for reconstruction in native C++.

Prefer a subsystem that:

- Has identifiable inputs and outputs.
- Can be isolated from presentation.
- Can be validated against original game evidence.
- Requires minimal manual gameplay.
- Provides reusable infrastructure for subsequent reconstruction.

The POC must demonstrate actual reconstructed behaviour rather than merely approximate visually similar gameplay.

Use the existing project's evidence and fidelity policies. Distinguish exact reproduction, behavioural equivalence, approximation and unsupported behaviour.

Do not fit arbitrary constants to observed results or claim fidelity without supporting evidence.

If a complete executable POC is not feasible within the investigation budget, document the blockers and deliver the strongest validated intermediate result.

## 8. Long-term automation architecture

Design the eventual Match Engine development workflow around the following cycle:

1. Automatically establish a gameplay scenario.
2. Run the original game.
3. Capture relevant state and events.
4. Execute the reconstructed subsystem using equivalent inputs.
5. Compare results automatically.
6. Identify divergences.
7. Investigate discrepancies using static and runtime evidence.
8. Correct the reconstruction.
9. Repeat verification.

The long-term goal is for agents to perform the majority of this cycle independently.

Manual human involvement should be reserved for situations where automation is genuinely unavailable or visual judgement is essential.

## 9. Documentation and dashboard

Maintain a dedicated Match Engine research section containing:

- Architecture maps.
- Function and structure catalogues.
- Confirmed findings.
- Probable interpretations and hypotheses.
- Automation capabilities and limitations.
- Runtime capture inventory.
- Experiment results.
- POC progress.
- Known blockers.
- Dependencies.
- Proposed milestones and acceptance criteria.

Prepare the findings for integration into the existing project dashboard as a separate Match Engine section without disrupting the Master League dashboard.

Use the project's existing documentation, evidence classification, naming and verification conventions.

## 10. Scope, priorities and stop conditions

This is a three-day preliminary investigation, not an attempt to reconstruct the entire Match Engine.

Priority order:

1. Understand the existing project and isolate the workstream.
2. Establish the Match Engine architecture.
3. Investigate automated match execution.
4. Establish automated runtime capture.
5. Establish reproducible experiments.
6. Produce a bounded executable POC.
7. Document the formal reconstruction roadmap.

Prioritise reusable infrastructure and information gain over raw implementation volume.

Do not expand into unrelated investigations. Avoid spending excessive time on a single blocked approach when alternatives exist.

Use existing captures and static analysis before requesting new manual runtime work.

If you require my involvement, consolidate requests into clearly defined batches. Explain exactly what I need to do, why it cannot currently be automated and what evidence the action will produce.

Do not repeatedly ask me to play matches when an automated alternative could reasonably be developed.

Keep the primary Master League workstream unaffected. Never attach a second debugger, replace live saves or take control of the VM while the primary workstream is using it.

## Final deliverables

At the end of the investigation, provide:

- A Match Engine architecture report.
- A documented function and structure catalogue.
- An assessment of automated match execution feasibility.
- Reusable automation and capture tooling, where feasible.
- Reproducible experiment methodology.
- A validated executable POC, or documented intermediate results and blockers.
- A proposed milestone-based Match Engine reconstruction roadmap.
- An assessment of how much future work can be performed autonomously.
- A list of outstanding technical uncertainties and recommended next investigations.

Commit all work to the isolated branch and prepare a clear handoff for the primary project.

Begin by reviewing the existing project resources and producing a concise investigation plan. Then proceed with independent static analysis and tooling development. Do not wait for my approval on routine read-only research or isolated implementation work.