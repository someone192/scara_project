# Robotic arm for moving checkers

**First concept · unbuilt SCARA model.** My teacher, Ildar Latypov, suggested a SCARA arm. I designed the parts in CAD and described the joints in ROS 2. The files below document that first design.

A separate vertical slide added more complexity than I wanted. I’m exploring a lightweight articulated arm inspired by the SO-101. The camera mount and gripper are still planned. I have not built or tested the new design.

## Inspect the geometry

| Export | Contents | Status |
| --- | --- | --- |
| [Three-link model](cad/portfolio/three-links/scara_exosceleton.urdf) | Three meshes and two continuous joints | Single root at Component2_1 |
| [Six-link export](cad/portfolio/six-links/scara_exosceleton.urdf) | Six meshes, two continuous joints and one prismatic joint | Three independent roots. Inspect individual parts before assembling the tree. |

Keep each URDF with its adjacent meshes folder. The six-link export has roots Component1_1, Component2_1 and Component4_1. It needs verified parent connections and transforms before it can serve as one ROS robot description.

## Next measurement

I need to check the board dimensions and the base position before I can verify that the gripper reaches every square. I will also need to measure the checker diameter and the clearance between pieces.
