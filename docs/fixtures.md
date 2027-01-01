# Assembly fixtures

Products are often built on fixtures, which hold the parts until they are fastened together, or show where they belong. Models can have these fixtures in them. The author marks them, so that Spark Assembler does not take them for parts of the product.

## In Author

Select a part or an assembly in the tree, and choose **Assembly fixture** with a right click or in the menu View. The same choice again makes it a normal part. The tree shows fixtures in italics, with "(fixture)" behind the name.

## What it means

- An assembly that is a fixture stays in one piece. All in it belongs to the fixture.
- No step adds a fixture. Marking one takes it out of the steps that added it, and "Add selected parts" leaves it out. When a step adds an assembly with a fixture inside, the fixture is not among the parts that it adds.
- It is there from the first step to the last, also in Operator, in browsers and in the pictures of the steps.
- It stays in its place in the exploded view, and the parts of the product come out of it.
- Parts arrive from a side where the fixture is not in their way.
- "Fill from parts" does not count its screws, and no tool is shown on them.
- A model without steps gets one for each part, but none for fixtures.
- The names of the fixtures are on the first page of the PDF, and in the first step in Operator and in browsers.
- A part that is no fixture any more is in no step, so it is there from the start until the author adds it to one.

## In the code

`core::Model::fixtures` has the IDs, and `project_file.md` says how they are saved. `fixtures.hpp` has the rules. Whoever asks whether a step adds a part uses `AddsPart` from there, and never compares with `Step::parts` alone.

## Not built

- A step from which a fixture is there, or after which it is taken away.
- Finding fixtures by their names.
