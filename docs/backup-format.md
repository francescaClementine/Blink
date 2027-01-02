# Backup file format

A Blink backup is one UTF-8 JSON file that holds settings and daily stats. Blink writes it to the place you choose and never uploads it.

```json
{
  "schema_version": 1,
  "settings": {
    "work_seconds": 1200,
    "break_seconds": 20,
    "strict_mode": false
  },
  "daily_stats": [
    {
      "date": "2027-01-01",
      "completed_breaks": 5,
      "skipped_breaks": 0,
      "snoozed_breaks": 3,
      "active_seconds": 7200
    }
  ]
}
```

[`linux/tests/data/backup-v1.json`](../linux/tests/data/backup-v1.json) is a complete example that the tests read.

## Top level

| Key | Type | Notes |
| --- | --- | --- |
| `schema_version` | integer | Required. This document describes version `1`. |
| `settings` | object | Optional. |
| `daily_stats` | list | Optional. |

A file needs `settings`, `daily_stats` or both.

## Settings

Every key is optional. A missing key leaves the current value alone.

| Key | Type | Platforms |
| --- | --- | --- |
| `work_seconds` | integer | Linux, Android |
| `break_seconds` | integer | Linux, Android |
| `snooze_seconds` | integer | Linux, Android |
| `away_reset_seconds` | integer | Linux, Android |
| `idle_pause_seconds` | integer | Linux |
| `break_mode` | `"overlay"` or `"notification"` | Android |
| `sound_enabled` | boolean | Linux, Android |
| `strict_mode` | boolean | Linux, Android |
| `stretch_reminder_enabled` | boolean | Linux, Android |
| `rotating_prompts` | boolean | Linux, Android |
| `start_automatically` | boolean | Linux (start on login), Android (start on boot) |
| `water_enabled` | boolean | Linux, Android |
| `water_goal_ml` | integer | Linux, Android |
| `break_note` | string, up to 120 characters | Linux, Android |

An app ignores keys for settings it does not have. Each app also has its own limits, so a number outside the limits of the importing app keeps the current value, and the preview says how many were left alone.

The custom break chime is not part of a backup because it points to a file on one device.

## Daily stats

Each entry describes one local calendar day.

| Key | Type | Notes |
| --- | --- | --- |
| `date` | string | Required, `YYYY-MM-DD`. |
| `completed_breaks` | integer | 0 to 2147483647. Missing means 0. |
| `skipped_breaks` | integer | Same. |
| `snoozed_breaks` | integer | Same. |
| `active_seconds` | integer | Same. |

## Import rules

- **All or nothing.** The whole file is checked first. If anything is invalid, nothing is imported. This covers broken JSON, a wrong type, an impossible date, and a negative or too large count.
- **Preview first.** The app shows what will change and waits for confirmation.
- **Days are merged, never replaced.** When a day is on the device and in the file, each count keeps the higher number. Importing the same file twice changes nothing, and importing never lowers a count. Counts are not added together, so if two devices were used on the same day, the result is the higher count, not the sum.
- **Duplicate dates** in one file follow the same rule.
- **Unknown keys** are ignored at every level.
- **Limits.** Files over 2 MB or nested more than 32 levels deep are refused.

## Changing the format

Adding an optional key does not need a new version, because older apps ignore it. Raise `schema_version` when an older app would misread the file. Apps refuse a version newer than they know and ask the user to update Blink.
