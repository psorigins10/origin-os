# Contributing to ORIGIN OS

Thank you for considering a contribution. ORIGIN OS is an early-stage systems project, and careful reviews, reproducible bug reports, documentation, and hardware testing are as valuable as new kernel code.

## Before you start

1. Read the root [README](README.md) and [documentation index](docs/README.md).
2. Review the [AI Contribution Policy](AIPOLICY), especially if you intend to use AI or LLM tools.
3. Review the subsystem documentation related to your change.
4. Check existing issues and pull requests to avoid duplicate work.
5. Build the project with the documented toolchain when possible; see the [cross-platform build guide](docs/development/cross-platform-build.md) for Linux, native Windows, and WSL2 setup.

## Development workflow

1. Fork the repository and create a focused branch.
2. Make the smallest coherent change that addresses the issue.
3. Update headers and documentation when interfaces or behavior change.
4. Build the affected targets and run the relevant emulator or hardware test.
5. Review the final diff for generated files, unrelated formatting, and debug leftovers.
6. Submit a pull request describing the motivation, implementation, risks, and validation performed.

## C and assembly conventions

- Use four spaces for C indentation and keep braces consistent with the surrounding subsystem.
- Use descriptive `snake_case` names for C functions and local variables.
- Use uppercase names for macros and protocol constants.
- Keep public declarations in headers and implementation details `static` where possible.
- Include the header that owns a declaration rather than duplicating a prototype.
- Check pointers and externally supplied sizes before dereferencing or indexing.
- Use fixed-width integer types for hardware registers and boot-protocol fields.
- Document hardware assumptions, calling conventions, register layouts, interrupt-frame layouts, and non-obvious invariants.
- Comments should explain *why* a constraint exists; avoid comments that merely repeat the next line of code.
- Keep assembly/C interfaces synchronized and document stack layout changes.

## Error handling and early boot

Early boot code cannot assume that the heap, scheduler, interrupts, or full logging facilities are available. Prefer bounded operations and simple failure paths. Do not introduce dependencies on services that have not yet been initialized.

Hardware-facing code must state relevant assumptions (I/O port, register format, alignment, memory mapping, privilege level, or firmware ownership). Never assume a device is present solely because a conventional address exists.

## Documentation expectations

- Update the relevant documentation with behavior changes.
- Distinguish implemented features from plans and research.
- Include build commands and expected outputs where useful.
- Explain limitations and unsupported configurations.
- Keep links relative and verify that referenced paths exist.

## Validation checklist

Before requesting review, perform the checks that apply to your change:

- [ ] Build the affected target(s) with the project toolchain.
- [ ] Run the QEMU boot workflow when the change affects startup or hardware initialization.
- [ ] Test on physical hardware only when it is safe and practical.
- [ ] Inspect serial output and debugger state for low-level changes.
- [ ] Check that public headers and documentation match implementation.
- [ ] Record tests that could not be run and explain why.

Do not claim a test passed unless it was actually run. If the toolchain or hardware is unavailable, state that clearly in the pull request.

## Bug reports

Include the commit or revision, host OS, compiler/tool versions, emulator or machine details, exact reproduction steps, expected behavior, actual behavior, and relevant serial logs or debugger output. Remove secrets and unrelated personal information from logs.

## Pull requests

A useful pull request description answers:

- What problem does this change solve?
- Why is this approach appropriate?
- Which subsystems or interfaces are affected?
- What validation was performed?
- What known limitations or follow-up work remain?
- Was AI or LLM assistance used? If so, identify the affected files or sections and describe the assistance provided, following the [AI Contribution Policy](AIPOLICY).

Keep pull requests focused. Large refactors should be split into reviewable steps whenever practical.