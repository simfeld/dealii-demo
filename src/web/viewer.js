// SPDX-License-Identifier: LGPL-2.1-or-later
// Shows a finite element solution with vtk.js. The arrays come straight from
// the solver, so no VTK file is written or parsed.
import '@kitware/vtk.js/Rendering/Profiles/Geometry';
import vtkActor from '@kitware/vtk.js/Rendering/Core/Actor';
import vtkColorTransferFunction from '@kitware/vtk.js/Rendering/Core/ColorTransferFunction';
import vtkDataArray from '@kitware/vtk.js/Common/Core/DataArray';
import vtkGenericRenderWindow from '@kitware/vtk.js/Rendering/Misc/GenericRenderWindow';
import vtkInteractorStyleManipulator from '@kitware/vtk.js/Interaction/Style/InteractorStyleManipulator';
import vtkInteractorStyleTrackballCamera from '@kitware/vtk.js/Interaction/Style/InteractorStyleTrackballCamera';
import vtkMapper from '@kitware/vtk.js/Rendering/Core/Mapper';
import vtkMouseCameraTrackballPanManipulator from '@kitware/vtk.js/Interaction/Manipulators/MouseCameraTrackballPanManipulator';
import vtkMouseCameraTrackballZoomManipulator from '@kitware/vtk.js/Interaction/Manipulators/MouseCameraTrackballZoomManipulator';
import vtkPolyData from '@kitware/vtk.js/Common/DataModel/PolyData';

// The "plasma" colour map: perceptually even, and readable with colour blindness.
const RAMP = ['0d0887','46039f','7201a8','9c179e','bd3786','d8576b','ed7953','fb9f3a','fdca26','f0f921'];
const rgb = hex => [0, 2, 4].map(i => parseInt(hex.slice(i, i + 2), 16) / 255);

export const rampCss = `linear-gradient(to top, ${RAMP.map(h => '#' + h).join(', ')})`;

export const isConstant = ([min, max]) => !(max - min > 1e-4 * Math.max(Math.abs(min), Math.abs(max)));

// kind: 'height' (flat, or raised into a surface), 'warp' (flat, drawn deformed)
// or 'surface' (already three-dimensional). trueHeight: do not rescale heights.
export function createViewer(container, {kind, trueHeight = false}) {
  const view = vtkGenericRenderWindow.newInstance({listenWindowResize: false});
  view.setContainer(container);
  const renderer = view.getRenderer(), renderWindow = view.getRenderWindow();
  const camera = renderer.getActiveCamera();

  const lut = vtkColorTransferFunction.newInstance(), meshLut = vtkColorTransferFunction.newInstance();
  const surfaceData = vtkPolyData.newInstance(), meshData = vtkPolyData.newInstance();
  const surfaceMapper = vtkMapper.newInstance({interpolateScalarsBeforeMapping: true, useLookupTableScalarRange: true});
  surfaceMapper.setLookupTable(lut);
  surfaceMapper.setInputData(surfaceData);
  // Push the surface back slightly, so that the mesh lines on it stay visible.
  surfaceMapper.setResolveCoincidentTopologyToPolygonOffset();
  surfaceMapper.setRelativeCoincidentTopologyPolygonOffsetParameters(1, 1);
  const surface = vtkActor.newInstance();
  surface.setMapper(surfaceMapper);
  // Mesh lines are white on the dark colours and black on the bright ones.
  const meshMapper = vtkMapper.newInstance({interpolateScalarsBeforeMapping: true, useLookupTableScalarRange: true});
  meshMapper.setLookupTable(meshLut);
  meshMapper.setInputData(meshData);
  const mesh = vtkActor.newInstance();
  mesh.setMapper(meshMapper);
  mesh.getProperty().setLighting(false);
  mesh.getProperty().setOpacity(0.5);
  renderer.addActor(surface);
  renderer.addActor(mesh);

  const flatStyle = vtkInteractorStyleManipulator.newInstance();
  flatStyle.addMouseManipulator(vtkMouseCameraTrackballPanManipulator.newInstance({button: 1}));
  flatStyle.addMouseManipulator(vtkMouseCameraTrackballZoomManipulator.newInstance({button: 1, scrollEnabled: true, dragEnabled: false}));
  const surfaceStyle = vtkInteractorStyleTrackballCamera.newInstance();

  let data = null, xyz = null, range = [0, 1], factor = 0, dark = false, fit = 1;
  let raised = kind === 'surface';

  // vtk.js fits the view to the height of the window. This is how much further
  // to zoom out so that the width fits too, with room for the colour bar.
  function fitFactor() {
    const w = container.clientWidth, h = container.clientHeight;
    return w && h ? Math.max(1, h / Math.max(w - 150, w / 2)) : 1;
  }
  const viewAngle = () => 360 / Math.PI * Math.atan(Math.tan(Math.PI / 12) * fit);

  function updateGeometry() {
    if (!data) return;
    // In the raised view, height shows the solution, scaled to a fixed size.
    const {points, values, vectors} = data;
    xyz = points.slice();
    if (kind === 'warp') for (let i = 0; i < xyz.length; i++) xyz[i] += factor * vectors[i];
    if (kind === 'height' && raised && (trueHeight || !isConstant(range))) {
      const base = trueHeight ? 0 : range[0], scale = trueHeight ? 1 : 1 / (range[1] - range[0]);
      for (let i = 0; i < values.length; i++) xyz[3 * i + 2] = scale * (values[i] - base);
    }
    surfaceData.getPoints().setData(xyz, 3);
    surfaceData.getPolys().setData(data.quads);
    const scalars = vtkDataArray.newInstance({name: 'solution', values: data.values});
    surfaceData.getPointData().setScalars(scalars);
    meshData.getPointData().setScalars(scalars);
    surfaceData.modified();
    meshData.getPoints().setData(xyz, 3);
    meshData.getLines().setData(data.lines);
    meshData.modified();
  }
  function updateColours() {
    const colours = RAMP.map(rgb);
    const flat = isConstant(range);
    lut.removeAllPoints();
    colours.forEach((c, i) => {
      const x = range[0] + (flat ? 1 : range[1] - range[0]) * i / (colours.length - 1);
      lut.addRGBPoint(x, ...c);
    });
    const top = flat ? range[0] + 1 : range[1], at = t => range[0] + t * (top - range[0]);
    meshLut.removeAllPoints();
    for (const [t, c] of [[0, 1], [0.58, 1], [0.62, 0], [1, 0]]) meshLut.addRGBPoint(at(t), c, c, c);
    for (const table of [lut, meshLut]) { table.setMappingRange(range[0], top); table.updateRange(); }
    renderer.setBackground(...rgb(dark ? '191919' : 'ffffff'));
  }
  function resetCamera() {
    camera.setParallelProjection(!raised);
    camera.setFocalPoint(0, 0, 0);
    if (kind === 'surface') { camera.setPosition(4, -2.4, 2); camera.setViewUp(0, 0, 1); }
    else if (raised) { camera.setPosition(-2, -4, 2.6); camera.setViewUp(0, 0, 1); }
    else { camera.setPosition(0, 0, 5); camera.setViewUp(0, 1, 0); }
    camera.setViewAngle(30);
    // Fixed bounds, so that the view does not depend on the frame that is shown.
    renderer.resetCamera(kind === 'surface' ? [0, 1, -1, 1, -1, 1] : [-1, 1, -1, 1, trueHeight && raised ? -1 : 0, raised ? 1 : 0]);
    fit = fitFactor();
    camera.setViewAngle(viewAngle());
    if (!raised) camera.setParallelScale(1.04 * fit);
    renderer.resetCameraClippingRange();
    renderWindow.render();
  }
  function setRaised(on) {
    raised = on;
    view.getInteractor().setInteractorStyle(raised ? surfaceStyle : flatStyle);
    // Exact colours when flat; some shading to show the shape when raised.
    surface.getProperty().setAmbient(raised ? 0.5 : 1);
    surface.getProperty().setDiffuse(raised ? 0.5 : 0);
    updateGeometry();
    resetCamera();
  }

  new ResizeObserver(() => {
    // Keep the user's zoom, and only correct for the new window shape.
    const before = fit;
    fit = fitFactor();
    camera.setParallelScale(camera.getParallelScale() * fit / before);
    camera.setViewAngle(viewAngle());
    view.resize();
    renderWindow.render();
  }).observe(container);
  setRaised(raised);

  return {
    setData(newData, newRange, newFactor) {
      const first = !data;
      data = newData; range = newRange; factor = newFactor;
      updateColours(); updateGeometry();
      if (first) resetCamera();
      renderer.resetCameraClippingRange();
      renderWindow.render();
    },
    setDark(on) { dark = on; updateColours(); renderWindow.render(); },
    setMesh(on) { mesh.setVisibility(on); renderWindow.render(); },
    setRaised, resetCamera,
    positions: () => xyz,   // where the points are drawn
    // Mesh coordinates under a pointer position; only meaningful when flat.
    toWorld(clientX, clientY) {
      const box = container.getBoundingClientRect(), gl = view.getApiSpecificRenderWindow(), [w, h] = gl.getSize();
      const p = gl.displayToWorld((clientX - box.left) / box.width * w, (1 - (clientY - box.top) / box.height) * h, 0, renderer);
      return [p[0], p[1]];
    },
  };
}
