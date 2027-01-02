# Number tools

Two conversion rows: hexadecimal to decimal, and decimal back to hex.

![The page with a hex value typed in](screenshots/number-tools.png)

* **Hex row** — type a hexadecimal number into the field (the `0x` in front of it is a
  label, not typed text); its decimal value appears to the right of the arrow.
* **Decimal row** — type a decimal number; its `0x`-prefixed hexadecimal appears to the
  right of the arrow.
* **Live** — each output updates while you type. An empty or invalid input (a character
  outside its base, or a value past 2^64-1 — values are 64-bit unsigned) simply leaves
  its output empty.
* **Outputs** — read-only fields, meant to be copied from, never typed in. The two rows
  share one grid, so the inputs and outputs line up in columns, and widening the window
  splits the extra width evenly between the input and output columns.
