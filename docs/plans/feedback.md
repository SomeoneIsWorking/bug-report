# Feedback, not only bugs

Asked 2026-12-01 (Fedora and the Ally): "I had some new reports on here and on Ally, some are more of a feedback than
bug report, maybe we can rename bug report to feedback or assume it is".

## Design
- What the player writes is feedback: a defect, a wish or a remark. Whoever reads a report files it by what it says,
  a problem as an issue and anything else as a plan, and works it; feedback is never parked as an idea (user,
  2026-12-01: "nu uh, not ideas, start with what I've reported like this").
- The player-facing name becomes "Feedback": the form's heading, the menu row and the prompts that open it.
- One field (asked 2026-12-01, built): "And the title and description, two fields, isn't necessary imo, just one feedback
  textarea would be fine". The form has one textarea; the report's title is its first line.

## State
Built 2026-12-01 (bug-report 5b804b5, 2903610; psxport 5a174cdb): the form is "Feedback" with one field, and a PSX
report names the running title. Reports still land in `bug-reports/`.
