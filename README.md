# SCARA arm

**Design in progress.** I am working on a SCARA manipulator and learning to describe its joints and geometry in ROS 2. The current CAD exports document the mechanism before hardware testing.

## Inspect the geometry

| Export | Contents | Status |
| --- | --- | --- |
| [Three-link model](cad/portfolio/three-links/scara_exosceleton.urdf) | Three meshes and two continuous joints | Single root at Component2_1 |
| [Six-link export](cad/portfolio/six-links/scara_exosceleton.urdf) | Six meshes, two continuous joints and one prismatic joint | Three independent roots. Inspect individual parts before assembling the tree. |

Keep each URDF with its adjacent meshes folder. The six-link export has roots Component1_1, Component2_1 and Component4_1. It needs verified parent connections and transforms before it can serve as one ROS robot description.

## Next measurement

I want to bring a pen back to one target repeatedly and measure the spread of the marks. This would give me a repeatability baseline before comparing actuators. No physical repeatability result is available yet.
