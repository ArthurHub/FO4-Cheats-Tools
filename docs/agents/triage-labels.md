# Triage Labels

The skills speak in terms of five canonical triage roles. This file maps those roles to the strings used in this repo's issue tracker. The tracker is local markdown (`docs/tickets/`), so a role is recorded as the `Status:` line near the top of a ticket file, not as a label.

| Label in mattpocock/skills | Status in our tickets | Meaning                                  |
| -------------------------- | --------------------- | ---------------------------------------- |
| `needs-triage`             | `needs-triage`        | Maintainer needs to evaluate this issue  |
| `needs-info`               | `needs-info`          | Waiting on reporter for more information |
| `ready-for-agent`          | `ready-for-agent`     | Fully specified, ready for an AFK agent  |
| `ready-for-human`          | `ready-for-human`     | Requires human implementation            |
| `wontfix`                  | `wontfix`             | Will not be actioned                     |

When a skill mentions a role (e.g. "apply the AFK-ready triage label"), set the ticket's `Status:` line to the corresponding string from this table.

Edit the "Status in our tickets" column to match whatever vocabulary you actually use.
