# Usage accounting

Costs are recorded from fields returned by the upstream response. The proxy does
not estimate token prices from a local rate table.

- OpenCode Go reports `usage.opencode.allowance` on the final usage event of a
  response. The value is in Go meter units: `list_cost × $60 ÷ model allowance`.
  The proxy converts it to the user's allocated subscription cost:
  `allowance × plan_price / $60`, where plan price is `$10` for `go` and `$40`
  for `go-plus`. If a positive `usage.cost` is reported (a balance charge), that
  dollar amount is recorded directly. Free models with zero cost record zero.
- Surplus Intelligence reports `usage.buyer_cost_micro` as an integer number of
  micro-USD. It is converted exactly at `1,000` nanodollars per micro-USD.
  Missing or malformed values leave the request cost unset and log a warning.
  No cost-header fallback is used; asynchronous reconciliation via
  `GET /v1/requests/{id}` is not implemented.

For streamed responses, usage is read from the event carrying the final usage:
the final Chat Completions chunk (with `include_usage`), the terminal Responses
event, the Messages `message_delta` event (merged with `message_start`), or the
Gemini final chunk/JSON array element.

Request costs are rounded to integer nanodollars. A missing or malformed cost
field leaves `cost_nanodollars` unset and logs a warning; it is never treated as
zero unless the provider explicitly reports zero.
