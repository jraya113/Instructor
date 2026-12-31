# An instruction with a link to its assembly

For the tests of the link in `docs/model_link.md`, here and in Spark Vault. Everything in it was made up for tests.

| File | What it is |
| --- | --- |
| `Work instructions/cover.winst` | Three steps with pictures, a video, a sound and a drawing. Author saved it unchanged, after it opened the presentation `cover_instructions.SPARK` of the folder `spark/examples` beside this assembly |
| `Cover/cover_assembly.SPARK` | The assembly that it names: `../Cover/cover_assembly.SPARK`. It uses the other files, and has a copy of each inside |
| `Cover/housing.SPARK`, `gasket.SPARK`, `cover.SPARK` | Its parts. All four files are those of `spark/examples` |

`model.source.sha256` is the checksum of `cover_assembly.SPARK`. So a change of that file needs a new `cover.winst`.
