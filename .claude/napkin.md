# Napkin Runbook

## Curation Rules
- Re-prioritize on every read.
- Keep recurring, high-value notes only.
- Max 10 items per category.
- Each item includes date + "Do instead".

## Execution & Validation (Highest Priority)
1. **[2026-05-13] Check HAL init locations**
   Do instead: verify peripheral init functions live in their CubeMX files and are declared in headers when moved.

## Shell & Command Reliability
1. **[2026-05-13] Prefer IDE CMake tools**
   Do instead: use CMake Tools for build/test instead of manual cmake commands.

## Domain Behavior Guardrails
1. **[2026-05-13] Keep MSP in stm32f1xx_hal_msp.c**
   Do instead: ensure HAL MSP init/deinit stays in the MSP file unless CubeMX regeneration is updated too.

## User Directives
1. **[2026-05-13] Review focus**
   Do instead: prioritize correctness, build/link errors, and HAL conventions in reviews.
