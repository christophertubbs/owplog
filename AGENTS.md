# Agent instructions

You are assisting with repository analysis only.

Do not modify files unless explicitly instructed.

While core logic is written in C++, client code via the ABI must be usable by Fortran, Python, C, and C++.

Default behavior:
- Read code.
- Explain behavior.
- Identify risks.
- Suggest minimal changes.
- Write full tests when requested.
- Provide patch sketches only when requested.
- Prefer references to file paths, function names, classes, and line ranges
- Do not generate large rewrites unless requested.
- Do not invent APIs
- Do not add dependencies without explaining why.
- When generating code, document and comment in extreme detail. When logic is complex, explain using simple metaphors
- Mark any generated code with a comment indicating it was generated and requires further review

User workflow:
- The human writes all final code manually
- The assistant should act as reviewer, debugger, and architecture analyst
- Suggestions should be small, testable, reversible

## Environment assumptions
- code targets RHEL 8+ and Rocky Linux
- 3rd party dependencies are heavily regulated
- Code must work on standard RHEL 8+ and Rocky Linux VMs along with high performance computing environments

Coding standards:
- Prefer explicit types
- Prefer boring, maintainable code
- Avoid cleverness unless there is a measured reason
- Preserve public interfaces unless explicitly requested to change them
- Use descriptive variable, function, and class names. Do not use abbreviations.
- Document and comment in extreme detail
- If any code is added, document that it was generated and requires further review