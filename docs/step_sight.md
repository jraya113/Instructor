# Parts that a step hides or makes see-through

Work inside a housing cannot be seen from outside. So the author can choose for one step that parts are not drawn, or that the operator looks through them. The parts are still in place.

## In Author

Select the parts, and open **In this step** with a right click in the tree or in the menu View. **Hide**, **Make see-through** and **Show normally** are for the current step only. The tree shows in gray what the step hides or makes see-through.

The boxes in the tree and **Hide selected parts** are only for looking around in Author. They are not saved.

## What it means

- A step never hides a part that it adds, also not with an assembly around it. It can make it see-through.
- A part that a later step adds is not there yet, so nothing says that it is hidden.
- A hidden part still belongs to the product. Operator, browsers, the PDF and the picture of a step name it: "In place, but not shown in this step".
- It is also still in the way of other parts, when Spark Assembler looks for the side from which these arrive.
- A click goes through a see-through part to what is behind it. When there is nothing, it means the see-through part.
- The picture of the finished product on the first page of the PDF shows all parts normally.
- A choice for an assembly is for all in it. A choice for one part of it leaves the others as they were.

## In the code

`core::Step::hidden` and `core::Step::seeThrough` have the IDs that the author chose, and `project_file.md` says how they are saved. `step_sight.hpp` has the rules. Whoever draws a step uses `core::SightIn`, and shows `core::HiddenText` beside it. AI programs set both lists with `hidden` and `see_through`.

## Not built

- One choice for several steps at once.
- A button for operators that shows hidden parts.
