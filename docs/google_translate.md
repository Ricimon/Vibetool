# Google Translate

Translate typed text between languages, using Google's endpoint over HTTPS.

![The page with text in and no result yet](screenshots/translate-ready.png)

* **Text** — the input box ("Type something") takes plain text: dropped or pasted rich
  text is stripped of formatting before it is translated. The output box ("Translation")
  shows the result; a Clear button sits beside the input.
* **Languages** — two dropdowns under the boxes: source and target. The source list
  starts with "Auto detect" (the server works out the input language itself); the target
  list is plain languages. Beside each box stands a column of radio buttons, one per
  language in the list — clicking one sets that box's dropdown. While the source sits on
  auto, the box shows what the server detected, as "Auto detect - <language>".
* **Phonetic readings** — when the answer carries them (the CJK scripts), gray reading
  lines appear beneath each text box, and hide again when the answer doesn't.
* **Proxy fallback** — a checkbox switches on searching for working egress points: if
  the connection to Google fails, the app tries candidates until one works. A status
  line reports it ("Searching for proxy...", "Trying <egress>...", "Used proxy
  <egress>", or "No proxies functional"), and a Retry button searches again.
* Failures show as a red error line beneath the output box.

![The same text translated](screenshots/translate-result.png)
