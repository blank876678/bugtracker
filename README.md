# Bug Tracker

A local command-line bug tracker written in C. The project covers six of the ten planned features. The 60% milestone is based on feature count.

## Build and run

Use a C compiler and Make on Linux or macOS.

```sh
make
./bugtracker help
```

## Implemented features

1. Create a bug with a title, description, priority, and automatic ID.
2. List bugs with their IDs, statuses, and priorities.
3. View a bug's full details by ID.
4. Update a bug's status. New bugs start as `open`.
5. Update a bug's priority.
6. Save bugs locally so they are available across runs.

```sh
./bugtracker add high "Settings page freezes" "Click Save after changing the theme."
./bugtracker list
./bugtracker show 1
./bugtracker status 1 in-progress
./bugtracker priority 1 medium
./bugtracker status 1 closed
```

Statuses are `open`, `in-progress`, and `closed`. Priorities are `low`, `medium`, and `high`. Quote titles and descriptions that contain spaces. Titles can use up to 120 bytes and descriptions up to 1,000 bytes. Both must fit on one line and contain no tabs.

Run commands from the same directory to use the same `bugs.tsv` file. Each directory has its own bug list.

## What's missing

7. Editing a bug's title and description after creation.
8. Searching by keyword and filtering by status or priority.
9. Assigning bugs to individual owners.
10. Recording a history of changes to each bug.
