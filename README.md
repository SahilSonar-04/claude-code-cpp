# 🤖 claude-code

A fully functional AI coding assistant built from scratch in **C++23** — powered by an LLM backend via OpenRouter.

---

## Overview

`claude-code` is a terminal-based agentic coding assistant that understands natural language prompts and autonomously reads, writes, and executes code on your machine. It implements a real **agent loop** — the model reasons, calls tools, observes results, and loops until the task is complete.

No frameworks. No SDKs. Pure C++.

---

## Features

- **Agent loop** — multi-turn conversation with tool call → result → reasoning cycles
- **Tool calling** — OpenAI-compatible function calling via OpenRouter
- **`Read`** — reads any file from disk and feeds it to the model
- **`Write`** — writes or overwrites files with model-generated content
- **`Bash`** — executes shell commands and captures stdout + stderr
- **Conversation history** — full message history passed on every turn for context continuity
- **Error handling** — graceful HTTP/JSON failure recovery with descriptive output

---

## Tech Stack

| Layer | Technology |
|---|---|
| Language | C++23 |
| HTTP Client | [cpr](https://github.com/libcpr/cpr) |
| JSON | [nlohmann/json](https://github.com/nlohmann/json) |
| LLM Backend | OpenRouter API (OpenAI-compatible) |
| Model | `anthropic/claude-haiku-4.5` |
| Build System | CMake + vcpkg |

---

## Getting Started

### Prerequisites

- CMake ≥ 3.13
- [vcpkg](https://github.com/microsoft/vcpkg) installed and `VCPKG_ROOT` set
- An [OpenRouter](https://openrouter.ai/) API key

### Build

```sh
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake
cmake --build ./build
```

Or just use the provided script:

```sh
./your_program.sh -p "your prompt here"
```

### Environment Variables

```sh
export OPENROUTER_API_KEY=your_api_key_here
export OPENROUTER_BASE_URL=https://openrouter.ai/api/v1  # optional, this is the default
```

### Usage

```sh
./build/claude-code -p "Read main.cpp and explain what it does"
./build/claude-code -p "Write a fizzbuzz program in Python and run it"
./build/claude-code -p "Find all TODO comments in the src/ directory"
```

---

## How It Works

```
User Prompt
    │
    ▼
┌─────────────────────────────┐
│         Agent Loop          │
│                             │
│  1. Send messages + tools   │
│     to LLM via OpenRouter   │
│                             │
│  2. Receive response        │
│     ┌─────────────────┐     │
│     │ Has tool calls? │     │
│     └────────┬────────┘     │
│           yes│    no → print│
│              ▼    & exit    │
│  3. Execute tools:          │
│     • Read  → ifstream      │
│     • Write → ofstream      │
│     • Bash  → popen()       │
│                             │
│  4. Append tool results     │
│     to conversation         │
│                             │
│  5. Loop back to step 1     │
└─────────────────────────────┘
```

---

## Project Structure

```
.
├── src/
│   └── main.cpp          # Agent loop, tool execution, API integration
├── CMakeLists.txt        # Build configuration
├── vcpkg.json            # Dependencies (cpr, nlohmann-json)
├── vcpkg-configuration.json
└── your_program.sh       # Local build + run script
```

---

## Status

> 🚧 **Work in progress** — actively being developed.

Planned additions:
- [ ] `ListFiles` tool for directory traversal
- [ ] `Search` tool for grep-style codebase search
- [ ] Streaming output support
- [ ] Configurable model selection via CLI flag
- [ ] Token usage tracking

---

## License

MIT
