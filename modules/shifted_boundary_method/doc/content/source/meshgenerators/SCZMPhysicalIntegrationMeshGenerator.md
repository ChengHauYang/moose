# SCZMPhysicalIntegrationMeshGenerator

!syntax description /Mesh/SCZMPhysicalIntegrationMeshGenerator

The generator uses two reference meshes. The [!param](/Mesh/SCZMPhysicalIntegrationMeshGenerator/background) mesh assigns each Cartesian QUAD4 its nominal grain. The straight TRI6 mesh supplied through [!param](/Mesh/SCZMPhysicalIntegrationMeshGenerator/input) partitions each physical grain into pieces contained in individual background cells. Split its nodes along grain interfaces before applying this generator.

For each grain, the independent displacement coefficients live at vertices of its nominal cells. An additional active vertex evaluates the nearest nominal cell's bilinear polynomial at that vertex. Incident cells of the same grain share that evaluation. Every TRI6 node samples the resulting Cartesian polynomial. Since the TRI6 basis contains $1,x,y,xy$, interpolation reproduces that polynomial throughout each straight triangle. Distinct grains retain independent traces.

Use second-order Lagrange displacement variables. Apply essential conditions to the Cartesian nodesets named `sczm_controls_<background boundary>` and restrict the bulk kernels and materials to the physical grain blocks. The zero-dimensional control elements carry coefficients. For fixed reference geometry, the per-grain, per-background-cell volume centroid supplies the mean gradient used in plane-strain volumetric projection.

The benchmark uses this object as follows.

!listing modules/shifted_boundary_method/test/tests/physical_sczm/elastic.i block=Mesh

!syntax parameters /Mesh/SCZMPhysicalIntegrationMeshGenerator

!syntax inputs /Mesh/SCZMPhysicalIntegrationMeshGenerator

!syntax children /Mesh/SCZMPhysicalIntegrationMeshGenerator
