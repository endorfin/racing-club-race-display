import * as T from './three.js'

const TABLE_TO_FOOT = { shield: 8, lipo: 18 }
const PIN = '#cfd2d6'
const METALS = [PIN, '#d2ab45']
const GLASS = '#0a0a0c'
const COVER = 'Bildschirm, Rückdeckel'
const BLACK = '#1a1b1e'

const VIEWS = {
  front: { target: [0, 10, 60], from: [-0.42, -1, 0.32], distance: 330 },
  back: { target: [0, 28, 56], from: [-0.75, 1, 0.5], distance: 370 },
  truss: { target: [-33, 26, 62], from: [-0.9, 0.75, 0.25], distance: 190 },
  battery: { target: [0, 61, 20], from: [-0.35, 1, 0.55], distance: 270 },
  below: { target: [0, 34, 20], from: [-0.12, 0.1, -1], distance: 330 }
}

const stage = document.querySelector('.stage')
const status = document.getElementById('status')
const partName = document.getElementById('part')
const apart = document.getElementById('apart')
const clear = document.getElementById('clear')

const chosen = { battery: 'shield', joint: 'screw', cable: 'inside', view: 'back' }

function material(color, glow) {
  const metal = METALS.includes(color)
  return new T.MeshStandardMaterial({
    color,
    roughness: metal ? 0.32 : color === GLASS ? 0.12 : 0.62,
    metalness: metal ? 0.85 : 0,
    emissive: glow ? color : '#000',
    emissiveIntensity: glow ? 2 : 0
  })
}

function decode(text, Type) {
  return new Type(Uint8Array.from(atob(text), (c) => c.charCodeAt(0)).buffer)
}

function geometry({ v, f }) {
  const shape = new T.BufferGeometry()
  const points = Float32Array.from(decode(v, Int16Array), (n) => n / 50)
  shape.setAttribute('position', new T.BufferAttribute(points, 3))
  shape.setIndex(new T.BufferAttribute(decode(f, Uint16Array), 1))
  return T.toCreasedNormals(shape, 0.6)
}

function raceScreen() {
  const canvas = document.createElement('canvas')
  canvas.width = 960
  canvas.height = 720
  const c = canvas.getContext('2d')
  const text = (value, x, y, { font, color, align = 'left' }) => {
    c.font = font
    c.fillStyle = color
    c.textAlign = align
    c.fillText(value, x, y)
  }
  const bold = '700 56px system-ui, sans-serif'
  const rows = [
    ['Mika', 'Leader'],
    ['Jürgen', '+0,842'],
    ['Tom', '+1,317'],
    ['Bahnmeister77', '+2,905'],
    ['Ayşe', '+4,118'],
    ['Slotti', '+6,730']
  ]
  c.textBaseline = 'middle'
  c.fillStyle = '#000'
  c.fillRect(0, 0, 960, 720)
  c.fillStyle = '#fff'
  c.fillRect(0, 87, 960, 3)
  text('RENNEN', 24, 45, { font: `italic ${bold}`, color: '#fff' })
  text('3/10', 934, 45, { font: bold, color: '#fff', align: 'right' })
  rows.forEach(([name, gap], i) => {
    const y = 90 + i * 105
    if (i === 2) {
      c.fillStyle = '#434343'
      c.fillRect(0, y, 960, 103)
    }
    c.fillStyle = '#2b2b2b'
    c.fillRect(0, y + 103, 960, 3)
    if (i === 0) {
      c.fillStyle = '#fff'
      c.fillRect(12, y + 12, 90, 81)
    }
    text(i + 1, 57, y + 54, { font: bold, color: i ? '#fff' : GLASS, align: 'center' })
    text(name, 128, y + 54, { font: bold, color: i === 1 ? '#f02cff' : '#fff' })
    text(gap, 936, y + 54, {
      font: '500 52px ui-monospace, Menlo, Consolas, monospace',
      color: '#ddd',
      align: 'right'
    })
  })
  const texture = new T.CanvasTexture(canvas)
  texture.colorSpace = T.SRGBColorSpace
  texture.anisotropy = 8
  const mesh = new T.Mesh(
    new T.PlaneGeometry(57.6, 43.2),
    new T.MeshBasicMaterial({ map: texture, toneMapped: false })
  )
  mesh.rotation.x = Math.PI / 2
  return mesh
}

function createStage() {
  const renderer = new T.WebGLRenderer({ antialias: true, alpha: true })
  renderer.setPixelRatio(Math.min(devicePixelRatio, 2))
  renderer.shadowMap.enabled = true
  renderer.toneMapping = T.ACESFilmicToneMapping

  const scene = new T.Scene()
  scene.environment = new T.PMREMGenerator(renderer).fromScene(new T.RoomEnvironment(), 0.04).texture
  scene.environmentIntensity = 0.55

  const sun = new T.DirectionalLight('#fff', 1.9)
  sun.position.set(-190, -260, 330)
  sun.castShadow = true
  sun.shadow.mapSize.set(2048, 2048)
  Object.assign(sun.shadow.camera, {
    left: -170,
    right: 170,
    top: 170,
    bottom: -170,
    near: 50,
    far: 900
  })
  sun.shadow.bias = -0.0006
  sun.shadow.normalBias = 0.25
  const fill = new T.DirectionalLight('#fff', 1.3)
  fill.position.set(220, 300, 260)
  const table = new T.Mesh(
    new T.PlaneGeometry(1600, 1600),
    new T.ShadowMaterial({ opacity: 0.22 })
  )
  table.receiveShadow = true
  scene.add(sun, fill, table)

  const camera = new T.PerspectiveCamera(30, 1, 5, 3000)
  camera.up.set(0, 0, 1)
  const controls = new T.OrbitControls(camera, renderer.domElement)
  controls.minDistance = 40
  controls.maxDistance = 1200

  const draw = () => {
    table.visible = camera.position.z > 0
    renderer.render(scene, camera)
  }
  controls.addEventListener('change', draw)
  return { renderer, scene, camera, controls, draw }
}

function createCable(model, group) {
  const add = (shape, color, label) => {
    const mesh = new T.Mesh(shape, material(color))
    mesh.castShadow = true
    mesh.userData.label = label
    group.add(mesh)
    return mesh
  }
  const tube = (points, diameter, color, label) => {
    const curve = new T.CatmullRomCurve3(
      points.map((p) => new T.Vector3(...p)),
      false,
      'centripetal'
    )
    add(new T.TubeGeometry(curve, 120, diameter / 2, 12), color, label)
  }
  const block = (position, size, color, label) =>
    add(new T.BoxGeometry(...size), color, label).position.set(...position)

  const usb = (screen) => {
    const [px, py, pz] = model.plug
    const [ux, uy, dz] = model.usb
    const uz = screen + dz
    block([px - 3, py, pz], [8, 12, 4.5], PIN, 'Stecker USB-A')
    block([px - 17, py, pz], [20, 15.5, 8], BLACK, 'Stecker USB-A')
    block([ux - 5.6, uy + 3.2, uz], [10, 11, 8], BLACK, 'USB-C-Winkelstecker')
    const path = [
      [px - 26, py, pz],
      [px - 34, py - 2, pz + 1],
      [px - 36, py - 12, pz + 14],
      [px - 22, py - 22, screen - 14],
      [ux - 7, py - 28, uz - 2],
      [ux - 7, uy + 18, uz],
      [ux - 7, uy + 4, uz]
    ]
    tube(path, 3.4, BLACK, 'Kabel USB A auf C')
  }

  const inside = (screen, foot) => {
    const [x, y] = model.cable
    const [jx, jy, dz] = model.jst
    const jz = screen + dz
    const wires = [
      ['#d8202a', -0.75, 'Kabel, Plus (5 V)'],
      ['#17181b', 0.75, 'Kabel, Minus (GND)']
    ]
    for (const [color, o, label] of wires) {
      const base =
        chosen.battery === 'shield'
          ? [
              [-47 + o, model.cy + 2 + o * 2, 11.6],
              [-40, model.cy + 1 + o, 10.4],
              [x - 3, model.cy + o, 9.6],
              [x + o, model.cy - 1, 6],
              [x + o, model.cy - 5, 2.9],
              [x + o, y + 5, 2.9]
            ]
          : [
              [17, 40 + o * 2, 6],
              [6, 38 + o, 8],
              [-14, 33 + o, 8],
              [x + 3, y + 2 + o, 9]
            ]
      const up = [
        [x + o, y, foot + 1],
        [x + o, y, foot + 30],
        [x + o, y, foot + 44],
        [x - 3, y + o, foot + 54],
        [x - 11, y - 1 + o, foot + 59],
        [jx - 6, 24 + o, jz - 2 + o],
        [jx - 6.5, 16, jz + o],
        [jx - 5, jy + 1, jz + o],
        [jx - 1, jy, jz + o]
      ]
      tube([...base, ...up], 1.4, color, label)
    }
    block([jx - 0.8, jy, jz], [4, 4, 8], '#eee9dc', 'Stecker am Display')
  }

  return () => {
    for (const mesh of [...group.children]) {
      mesh.geometry.dispose()
      mesh.material.dispose()
      group.remove(mesh)
    }
    const foot = TABLE_TO_FOOT[chosen.battery]
    if (chosen.cable === 'usb') usb(foot + model.cz)
    else inside(foot + model.cz, foot)
  }
}

function start(model) {
  const { renderer, scene, camera, controls, draw } = createStage()
  const parts = []
  for (const { v, f, ...part } of model.parts) {
    const shape = geometry({ v, f })
    const look = material(part.c, part.glow)
    for (const at of part.at) {
      const mesh = new T.Mesh(shape, look)
      mesh.castShadow = mesh.receiveShadow = true
      parts.push({ ...part, at, mesh })
    }
  }
  parts.push({ l: 'Bild', k: 'both', g: 's', e: [0, -52, 30], at: [0, 2.38, 0], mesh: raceScreen() })
  scene.add(...parts.map((p) => p.mesh))

  const cable = new T.Group()
  scene.add(cable)
  const drawCable = createCable(model, cable)
  let picked = null

  function pick(mesh) {
    if (picked?.material.emissive) picked.material.emissive.set(picked.userData.glow ?? '#000')
    if (picked?.material.emissive) picked.material.emissiveIntensity = picked.userData.strength
    picked = mesh
    const found = parts.find((p) => p.mesh === mesh)
    partName.textContent = found?.l ?? mesh?.userData.label ?? ''
    if (!mesh?.material.emissive) return
    mesh.userData.glow = `#${mesh.material.emissive.getHexString()}`
    mesh.userData.strength = mesh.material.emissiveIntensity
    mesh.material.emissive.set('#2f7bff')
    mesh.material.emissiveIntensity = 0.45
  }

  function layout() {
    pick(null)
    const spread = Number(apart.value)
    const screen = TABLE_TO_FOOT[chosen.battery] + model.cz
    for (const part of parts) {
      const { mesh, at, e } = part
      mesh.visible =
        (part.k === 'both' || part.k === chosen.battery) && (!part.j || part.j === chosen.joint)
      mesh.position.set(
        at[0] + e[0] * spread,
        at[1] + e[1] * spread,
        at[2] + e[2] * spread + (part.g === 's' ? screen : 0)
      )
      if (!part.hull && part.l !== COVER) continue
      mesh.castShadow = !clear.checked
      Object.assign(mesh.material, {
        transparent: clear.checked,
        opacity: clear.checked ? 0.22 : 1,
        depthWrite: !clear.checked,
        needsUpdate: true
      })
    }
    cable.visible = spread < 0.02
    drawCable()
    draw()
  }

  function look() {
    const { target, from, distance } = VIEWS[chosen.view]
    const spread = Number(apart.value)
    controls.target.set(target[0], target[1] - spread * 12, target[2] + spread * 18)
    const reach = distance * (1 + spread * 0.45) * Math.max(1, 1.25 / camera.aspect)
    camera.position
      .set(...from)
      .normalize()
      .multiplyScalar(reach)
      .add(controls.target)
    controls.update()
    draw()
  }

  function offerFiles() {
    const { battery, joint } = chosen
    const file = `race-display-case-${battery}-${joint === 'snap' ? 'clips' : 'screws'}.zip`
    document.getElementById('files').href = `print/${file}`
    const name = (group) => document.querySelector(`[data-${group}='${chosen[group]}']`).textContent
    document.getElementById('files-note').textContent =
      `${name('battery')}, ${name('joint').toLowerCase()}. Noch nicht testgedruckt.`
  }

  function press(group) {
    for (const button of document.querySelectorAll(`[data-${group}]`))
      button.setAttribute('aria-pressed', button.dataset[group] === chosen[group])
  }

  for (const group of ['battery', 'joint', 'cable'])
    for (const button of document.querySelectorAll(`[data-${group}]`))
      button.onclick = () => {
        chosen[group] = button.dataset[group]
        const lipo = chosen.battery === 'lipo'
        if (lipo) chosen.cable = 'inside'
        document.querySelector('[data-cable=usb]').disabled = lipo
        press(group)
        press('cable')
        offerFiles()
        layout()
      }
  for (const button of document.querySelectorAll('[data-view]'))
    button.onclick = () => {
      chosen.view = button.dataset.view
      look()
    }
  apart.oninput = () => {
    layout()
    look()
  }
  clear.onchange = layout

  const canvas = renderer.domElement
  let down = null
  canvas.addEventListener('pointerdown', (e) => (down = [e.clientX, e.clientY]))
  canvas.addEventListener('pointerup', (e) => {
    if (!down || Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 5) return
    const box = canvas.getBoundingClientRect()
    const ray = new T.Raycaster()
    ray.setFromCamera(
      new T.Vector2(
        ((e.clientX - box.left) / box.width) * 2 - 1,
        1 - ((e.clientY - box.top) / box.height) * 2
      ),
      camera
    )
    const solid = parts.map((p) => p.mesh).filter((m) => m.visible && m.material.opacity === 1)
    const hit = ray.intersectObjects(cable.visible ? [...solid, ...cable.children] : solid)[0]
    pick(hit && hit.object !== picked ? hit.object : null)
    draw()
  })

  let sized = false
  new ResizeObserver(() => {
    const { clientWidth: width, clientHeight: height } = stage
    renderer.setSize(width, height)
    camera.aspect = width / height
    camera.updateProjectionMatrix()
    if (sized) draw()
    else look()
    sized = true
  }).observe(stage)

  apart.value = 0
  clear.checked = false
  stage.prepend(canvas)
  layout()
}

async function load() {
  const response = await fetch('model.json')
  if (!response.ok) throw new Error(response.status)
  return response.json()
}

try {
  const model = await load()
  try {
    start(model)
    status.textContent = ''
  } catch (error) {
    console.error(error)
    status.textContent = 'Dein Browser kann die 3D-Ansicht nicht anzeigen.'
  }
} catch (error) {
  console.error(error)
  status.textContent = 'Das Modell ließ sich nicht laden. Prüf dein Internet.'
}
