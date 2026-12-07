# Development and Verification Guidelines

These guidelines define the verification requirements for every new implementation, bugfix, refactoring, or modification to existing functionality.

The goal is to ensure correctness, memory safety, regression prevention, and integration reliability.

Here are some tools I use to assist me in development:

- clang scan-build
- clang-format
- ripgrep
- todo-tree
- valgrind
- sanitizers

## 1. Regarding new implementations or new features

New features are not the goal for this program in its current state. Changes should primarily focus on improving what already exists, though new approaches to solving the same problem may be welcome, depending on the case.

If you have an idea for a new feature, or if a proposed implementation is reasonably complex, it must first be discussed with the project's core maintainers.

## 2. Understand Before Modifying

Before implementing a change:

- Inspect the relevant source files and understand their responsibilities.
- Identify dependencies and components that may be affected.
- Examine existing tests and determine whether they adequately cover the affected functionality.
- Understand existing memory ownership, pointer lifetime, and resource management conventions.
- Avoid modifying unrelated components.

Do not assume that an implementation is isolated simply because it modifies a single function.

## 3. Bug Reproduction and Investigation

When a bug is discovered, do not immediately attempt to fix it without first understanding its behavior.

Whenever reasonably practical, establish a deterministic sequence of actions that reliably reproduces the bug.

The investigation should:

- Identify the initial conditions required to trigger the bug.
- Document the sequence of user actions, function calls, inputs, or events that lead to the failure.
- Record relevant input data and environmental conditions.
- Describe the expected behavior.
- Describe the actual behavior observed when the bug occurs.
- Identify whether the failure is deterministic, intermittent, or dependent on specific conditions.
- Investigate the underlying cause rather than merely addressing visible symptoms.

When possible, create a minimal reproduction case that isolates the problematic behavior.

**Reproduction is not mandatory when establishing one would be disproportionately difficult, time-consuming, or impractical.** In such cases, proceed with the investigation using available evidence, such as logs, debugging information, code analysis and existing test cases.

If reproduction is not feasible, briefly document why and describe the evidence used to identify the problem.

After fixing the bug:

- Re-run the original reproduction sequence, if available.
- Verify that the original failure no longer occurs.
- Add a regression test based on the reproduction case whenever practical.
- Verify that the fix does not introduce unexpected behavior.

If a deterministic reproduction cannot be established, document the investigation attempts, observed symptoms, and remaining uncertainty.

## 4. Testing Requirements

Every new implementation or bugfix should include appropriate tests.

Depending on the change, tests should cover:

- Normal operation.
- Boundary conditions.
- Invalid inputs.
- NULL pointers and other relevant pointer edge cases.
- Allocation failures, where practical.
- Empty inputs and unusually large inputs.
- Error handling and recovery.
- Repeated operations and resource cleanup.

For bugfixes:

- Reproduce the original bug whenever possible.
- Create a regression test that fails before the fix and passes afterward.
- Verify that the fix does not introduce regressions.

Do not write tests that merely reproduce the implementation's assumptions. Tests must independently validate expected behavior.

## 5. Memory Safety and Sanitizers

For C implementations, prioritize memory safety verification.

Whenever applicable, compile and execute the relevant tests using:

- AddressSanitizer (ASan).
- UndefinedBehaviorSanitizer (UBSan).
- Leak detection, when supported by the environment.

Look for:

- Buffer overflows and out-of-bounds accesses.
- Use-after-free.
- Double-free.
- Memory leaks.
- Invalid pointer dereferences.
- Uninitialized memory usage.
- Integer overflows and undefined arithmetic.
- Incorrect allocation sizes.
- Invalid pointer arithmetic.

There are already some tools available in Makefile, but any other approach is welcome. Obviously, it is not possible to find every bug this way, and one must also be careful about false positives.

Use Valgrind when appropriate, particularly when additional memory diagnostics are useful or sanitizers are insufficient.

Do not dismiss sanitizer reports without understanding their origin.

## 6. Integration Testing

Unit tests alone are insufficient for changes involving interactions between components.

Whenever practical, verify the implementation through direct integration tests.

Examples include:

- Testing interactions between internal modules.
- Creating temporary files and testing actual file operations.
- Testing complete input/output workflows.
- Exercising multiple components together.
- Testing resource initialization, usage, and cleanup.
- Reproducing realistic sequences of user operations.

Use Python, shell scripts, or other external tools when they provide a convenient way to construct test scenarios, generate inputs, automate execution, or validate outputs.

Python should preferably act as a test harness rather than replacing the actual implementation being tested.

## 7. Regression Testing

After implementing a change:

- Run existing tests relevant to the modified components.
- Run the broader test suite when practical.
- Check whether existing behavior has changed unexpectedly.
- Verify compatibility with existing interfaces and data structures.
- Check for unintended changes to memory ownership or resource lifetime.

A bugfix must not introduce new bugs in previously working functionality.

## 8. Additional Verification

Consider additional techniques when they provide meaningful coverage:

- Fuzz testing for parsers, lexers, input processing, and other suitable components.
- Stress testing for repeated operations and large inputs.
- Differential testing against an independent implementation.
- Static analysis using available tools.
- Automated test scripts for reproducible scenarios.
- Debugging with GDB when behavior is unexpected.

These techniques are encouraged when appropriate, but should not be used indiscriminately.

## 9. Build Verification

Verify that the modified code builds successfully using the project's existing build configuration.

Do not silently change compiler flags, build configurations, or project dependencies just to make a test pass.

When relevant, verify both regular and sanitizer-enabled builds.

## 10. Test Quality

Tests should be:

- Reproducible.
- Deterministic whenever possible.
- Independent of execution order.
- Easy to execute again.
- Focused on observable behavior.
- Free from unnecessary dependencies.

Avoid modifying production code solely to accommodate a poorly designed test.

Temporary test files and generated artifacts should be cleaned up appropriately.


## 11. Changelog Requirements
Every code modification must be documented in the project's CHANGELOG.md.

This includes:
- New features.
- Bugfixes.
- Refactoring.
- Performance improvements.
- Changes to existing behavior.
- Internal architectural changes.
- Build system and development tooling changes.
Each entry should:
- Briefly describe what changed.
- Explain the purpose of the modification.
- Mention relevant components or modules.
- Describe important behavioral changes when applicable.
For bugfixes, describe the problem that was fixed and, when relevant, the conditions under which it occurred.

Group related modifications into a single entry when appropriate. Avoid excessively verbose entries or documenting trivial implementation details.

Do not overwrite or remove existing changelog entries unless explicitly requested.

Always inspect the existing CHANGELOG.md before modifying it and preserve its established format.

A modification is not complete until its corresponding changelog entry has been added.

## 12. Completion Criteria

A change should not be considered fully verified until the relevant checks have been performed.

Before declaring completion, report:

1. What was implemented or fixed.
2. Which tests were created or modified.
3. Which tests were executed.
4. Whether regular and sanitizer builds succeeded.
5. Whether integration or regression tests were performed.
6. Any failures, warnings, or remaining concerns.
7. Which verification steps were not performed and why.

**Never claim that a test, build, sanitizer, or integration check passed if it was not actually executed.**

If a verification step cannot be performed, explicitly state the limitation.


## 13. Text formatting

There are rules in the makefile that ensure text files follow a
specific format. It would be worth keeping these in mind after
making any changes.

## 14. General Principles

- Correctness is more important than implementation speed.
- Prefer testing actual behavior over relying exclusively on code inspection.
- Prefer minimal, targeted changes.
- Do not introduce unnecessary abstractions or dependencies.
- Investigate unexpected behavior rather than working around it blindly.
- Treat memory safety and resource ownership as first-class correctness requirements.
- Do not consider successful compilation sufficient evidence of correctness.


## 15. How to start

If you don't know where to start, begin with the ROADMAP.md file, which contains potential future additions/improvements to the program.