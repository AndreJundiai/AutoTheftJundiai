---
name: open-world-gta-dev
description: Guide architecture, language choices, and gameplay systems for open-world GTA-style games. Use when the user asks about languages, engines, performance, vehicle physics, NPC traffic or pedestrian AI, world streaming, mission scripting, or code structures for GTA-like or open-world games.
---

# open-world-gta-dev

## Summary

Help design, architect, and implement systems for open-world games inspired by GTA. Balance performance, scalability, and development speed based on project scope and target engine.

## When to Use

* Choosing programming languages or game engines for an open-world or GTA-like project
* Designing world streaming, chunk loading, memory budgets, or LOD pipelines
* Building vehicle physics, driving controls, entering and exiting cars, or traffic AI
* Structuring pedestrian AI, wanted or law response systems, missions, inventories, or save states
* Debugging frame drops, physics instability, or large-world coordinate and memory issues

## Steps

1. Identify scope and constraints first: clarify whether the project is solo or team-based, prototype or full scale, and which engine and language are preferred.
2. Recommend a default stack and clear escape hatch instead of listing every option:
   * Default to C++ when maximum performance, memory control, and large-scale AAA or custom systems are the priority.
   * Default to C# when fast iteration, clean gameplay scripting, and solo or small-team productivity matter most.
   * Use shaders (HLSL or GLSL) for GPU visual effects and lightweight scripting layers for rapid mission logic when helpful.
3. Break down GTA-style features into modular decoupled systems:
   * World and streaming: split large maps into spatial cells or sectors with async loading, pooling, and distance-based detail.
   * Vehicles and driving: separate input, suspension or wheel forces, collision response, and enter or exit state transitions.
   * Traffic and pedestrians: use lightweight state machines, navmeshes or road splines, and proximity spawning around the player rather than simulating the whole map at full detail.
   * Missions and progression: drive missions with data or state machines and event triggers instead of giant hard-coded scripts.
4. Provide practical code skeletons, data layouts, or architecture diagrams tailored to the user's chosen language and engine, explaining why each design choice prevents common open-world bottlenecks.
5. Include concrete verification steps or profiling checks (such as frame time, active entity counts, memory usage, and edge-case tests) so the user can test whether the system holds up under load.

## Gotchas

* Avoid simulating full physics and complex AI for every NPC and vehicle across the entire map; keep detailed simulation near the player and use simplified states or pooling far away.
* Watch out for floating-point precision drift in very large worlds; use origin rebasing, sector coordinates, or double-precision world coordinates where needed.
* Do not tightly couple UI, mission scripts, audio, and vehicle physics; communicate through events or clean interfaces so features can be tested and changed safely.
* Keep code examples focused and readable, and point out where engine-specific APIs differ from plain language patterns.
