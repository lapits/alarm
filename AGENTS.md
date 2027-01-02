# Alarm project instructions

## Public repository

Publish only English text on GitHub. This includes documentation, diagram labels, PDFs, source comments, interface text, commit messages and pull request descriptions. Keep purchasing decisions, seller comparisons, order status and shipment schedules in the ignored `hardware/private/` directory. Keep editorial drafts and recordings in the separate local `media/studio/` repository. Review the staged diff and rendered materials before publishing.

## Interface checks

On November 15, 2026, the user requested a hidden desktop for computer-use tasks to avoid interrupting their work. Do not show clicks, switch visible windows or bring an application to the foreground for testing. If there is no supported hidden desktop, run background programmatic tests of our own application with its windows hidden. Report any testing limitations accurately. The user launches the application for interactive use.

After using Computer Use, end the tool session itself via `completion_summary`. Closing only the application or resetting the JavaScript context does not confirm that the Computer Use window has closed. Do not terminate the main Codex process or its automatically managed shared services to close the tool window.

## Project memory

This project uses the shared local Cognee server already connected to Codex through the `cognee` MCP at `http://localhost:8001/mcp`. There is no need for another server.

- The project dataset is `alarm`. Use the same dataset in worktrees because the main checkout is named `alarm`.
- Always pass `dataset_name="alarm"` to `remember`, `datasets="alarm"` to `recall`, and `dataset="alarm"` to `forget`. Use `shared` only when the user explicitly requests knowledge shared by all projects.
- Omit `session_id`. In this installation, session entries stay in a temporary cache.
- Run one broad search per topic. Treat empty results as final. Continue from repository sources if memory is unavailable. Repository sources take precedence.
- A connection to Cognee does not by itself authorize saving notes or indexing the repository. Save only what the user and project rules allow.
- Write each note in complete, self-contained sentences. State the fact or decision, then the reason, naming the project or object. Never store secrets, credentials, `.env` contents, keys or tokens.
- Old notes are not replaced automatically. When a decision changes, add a dated note stating which decision it supersedes.
- Obtain confirmation before calling `forget`.

## OpenSpec

- Before writing a proposal or design and before implementing a change in the apply workflow, run one `recall` on the topic. Consider relevant decisions and problems. Continue if the result is empty or Cognee is unavailable.
- After archiving a change, draft notes on decisions, reasons and lessons that the repository does not record. Show these notes with the dataset name `alarm` and save them only after the user confirms. Skip this step if there is nothing useful to save. Archiving never depends on it.
