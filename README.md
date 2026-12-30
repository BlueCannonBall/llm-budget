# LLM Budget

An LLM API proxy and budget limiter for OpenCode Go and Surplus Intelligence.
It supports OpenAI Chat Completions, OpenAI Responses, Anthropic Messages, and
Google Gemini formats (Gemini on Go only), authenticates callers with per-user API
keys, and rejects new requests when a user's five-hour or weekly dollar budget is
exhausted.

Budget checks happen before each outbound request. They are not hard spending
caps: an admitted request can exceed the remaining budget, and concurrent
requests or missing usage reports can cause overspending.

## Build and run

Requires a POSIX environment, a C++23 compiler and standard library, GNU Make,
CMake (used to build spdlog), and the OpenSSL and SQLite development headers.
SQLite must support `RETURNING` (3.35 or newer). The generated makefiles are
checked in, so normal builds do not require Polybuild. Make compiles Polyweb, its
Polynet submodule, and SJSON from source.

```sh
git submodule update --init --recursive
make -j2
```

Polybuild is only needed to regenerate the makefiles when source files, include
dependencies, or `Polybuild.toml` change: run `polybuild generate` before rebuilding.
Ordinary edits covered by the existing dependency rules only need `make`.

The server loads data and page assets from the current working directory, so run
it from the directory that holds them:

- `keys.json` — the provider keys. It is gitignored and not created for
  you; create it before the first run.

  ```json
  {
      "opencode-go": {
          "api_key": "your-go-key",
          "plan": "go"
      },
      "surplus-intelligence": "inf_..."
  }
  ```

  `opencode-go.plan` must be `"go"` or `"go-plus"`. Surplus Intelligence uses a
  plain string key. Invalid Go configuration stops startup; a missing provider
  key makes that provider return `503`.

- `llm-budget.db` — the SQLite database. It is created on first use and uses WAL
  mode, so SQLite may also create `llm-budget.db-wal` and `llm-budget.db-shm`.

- `web/` — the usage page's HTML, CSS, and JavaScript. Ship this tracked directory
  with the executable.

```sh
./llm-budget
```

The server listens only on `127.0.0.1`; `LLM_BUDGET_PORT` sets the port (default `8787`, range `1`–`65535`). The address is not configurable. Provider keys are loaded once at startup, so changes require a restart.

## Proxy

| Local route | User authentication | Available providers |
| --- | --- | --- |
| `POST /chat/completions` | `Authorization: Bearer <user API key>` | OpenCode Go, Surplus Intelligence |
| `POST /v1/messages` | `x-api-key: <user API key>` or Bearer authorization | OpenCode Go, Surplus Intelligence |
| `POST /responses` | `Authorization: Bearer <user API key>` | OpenCode Go, Surplus Intelligence |
| `POST /v1beta/models/{model}:generateContent` and `:streamGenerateContent` | `x-goog-api-key` or `key` query parameter | OpenCode Go |

Model names are provider-qualified:

```text
opencode-go/glm-5.3
opencode-go/deepseek-v4.1-flash
surplus-intelligence/deepseek-v4.1-flash-1017
```

Models must be provider-qualified. The model ID after the provider prefix is sent to the provider unchanged; there is no model catalog and no local protocol/model
restriction. Inbound rejections are forwarded unchanged.

Request preparation:

- Caller credentials are replaced with the selected provider key: Bearer for
  Chat Completions and Responses, `x-api-key` for Messages, `x-goog-api-key` for
  Gemini.
- Streaming Chat Completions requests get `stream_options.include_usage = true`
  so the final chunk reports usage/cost.
- Go requests preserve the caller's `User-Agent` (default `llm-budget/1.0`) and
  forward `x-opencode-session`, `X-Claude-Code-Session-Id`, `session-id`, and
  `thread-id` when present.
- Surplus Intelligence forwards the caller's `X-Min-Discount`,
  `X-SI-Route-Objective`, and `X-SI-Route-Tolerance-Pct` headers when present,
  and otherwise uses the same request routes without rewriting model IDs or
  cache/TTL fields.

## Usage accounting

There is no local token-rate pricing table. Costs come from the inbound response:

- **OpenCode Go**: `usage.opencode.allowance` (meter units; converted to the
  subscription share using the plan price and the `$60` meter scale), otherwise
  `usage.cost` when a balance charge is reported. Go reports these on the final
  usage event for streamed responses.
- **Surplus Intelligence**: `usage.buyer_cost_micro`, an integer in micro-USD
  (1 micro-USD = 1,000 nanodollars). The per-request charge header is not used.

Costs are stored in integer nanodollars. See [`docs/accounting.md`](docs/accounting.md)
for the exact fields and conversion rules.

## Manage users

```sh
./llm-budget user add <name> --five-hour-limit <dollars> --weekly-limit <dollars>
./llm-budget user list
./llm-budget user show <name>
./llm-budget user set-limits <name> --five-hour-limit <dollars> --weekly-limit <dollars>
./llm-budget key rotate <name>
```

Limits are nonnegative dollar amounts with at most nine decimal places. A zero
limit disables that window.

## Tests

Run the Python tests from the repository root after building the server:

```sh
python3 tests/cli.py ./llm-budget
python3 tests/usage_page.py ./llm-budget  # port 8787 must be free
python3 tests/proxy_limits.py ./llm-budget  # port 8787 must be free
python3 tests/usage_graph.py
```

The C++ provider test is a standalone `main()` program:

```sh
g++ -std=c++23 -O2 -I. tests/providers.cpp provider.cpp SJSON/src/value.cpp Polyweb/string.cpp -o test_providers
./test_providers
```

Database and SQLite tests:

```sh
g++ -std=c++23 -O2 -pthread -DSPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE \
    -I. -ISJSON/src -Ispdlog/include tests/database.cpp database.cpp \
    -o test_database -lssl -lcrypto -lsqlite3
g++ -std=c++23 -O2 -pthread -I. -ISJSON/src -Ispdlog/include tests/sqlite.cpp \
    -o test_sqlite -lsqlite3
./test_sqlite
```
