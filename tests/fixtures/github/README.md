Responses recorded from GitHub's API on 2026-10-06, trimmed to the fields SSU
reads (spec 05 design notes). `fidelityfx-prebuilt-v1.1.4.json` was made from
the repository's tree at v1.1.4, in the same format. Tests serve these instead
of the network.

`*-commits-*.json` (spec 06, recorded 2026-10-06): the commits API's list of
commits that changed each series folder (`commits?path=<folder>&per_page=100`),
trimmed to `sha`, the committer's date and the first line of the message.
`dlss-commits-rel.json` holds 23 commits (2.2.1 to 310.9.1),
`fidelityfx-commits-signedbin.json` 5 (SDK 2.0.0 to 2.3.0),
`fidelityfx-commits-prebuilt.json` 6 (SDK 1.1 to 1.1.4, and 2.0.0, which removed
the folder), `xess-commits-bin.json` 12 (1.0 to 3.0.2).
