# Project Rules

## Hard rules
1. Never write the assistant's name or the name of its maker anywhere: commits, comments, code, docs, PR text. No co-author or "generated with" lines.
2. Optimise everything for speed of execution and readability: meaningful naming, consistent formatting, modular code, DRY, simple control flow, clear comments, whitespace, limited scope, named constants.
3. Brief inline comments for any line whose purpose isn't glaringly obvious. Detailed comments at the top of each section.
4. Commit and push (git and GitHub) per completed feature or fix: new function, compiler fix, etc. Very small, very frequent commits. However, do still batch tiny changes together to avoid noise.
5. Every commit message must be explanatory: say what changed and why, not just "fix" or "update".
6. All comments are lowercase, except where a variable, function or type name is directly mentioned (keep its exact casing).
7. Minimize token usage: search with targeted patterns before opening files, read only needed line ranges, never re-read unchanged files, delegate noisy searches or test/build runs to subagents or quiet flags, skip narrating routine tool steps, and stop after two failed attempts on the same fix to report findings instead of looping.

## Style guide
- **Avoid unnecessary execution**: skip needless iterations, return early.
- **Happy path to the left**: handle edge cases in indented/guarded branches; keep main logic unindented.
- **Readability over terseness**: names carry meaning.
- **Guarded if / early exit**: handle special conditions up front, return immediately.
- **Avoid unnecessary iteration**: break or continue as soon as possible.
- **Negated conditions**: use them to dispatch edge cases and keep the happy path clear.
- **Explanatory variables / constants**: no magic numbers.
- **Meaningful variable names**.
- **DRY-ish**: reuse functions or loop instead of duplicating code.
- **Boolean expressions for assignment** instead of verbose if/else.
- **Declare variables locally**, close to where they're used.
- **Cache** expensive calculations.
- **Use maps/dictionaries** for lookups instead of repeated iteration.
