extends Node3D

const TRACK_HALF_WIDTH := 4.2
const TRACK_SPEED := 11.5

enum GateOp { ADD_SQUAD, MUL_SQUAD, SUB_SQUAD, DIV_SQUAD, FIRE_RATE, DAMAGE }

@onready var camera: Camera3D = $Camera3D
@onready var highway: MeshInstance3D = $Highway
@onready var world_root: Node3D = $WorldRoot
@onready var hud: CanvasLayer = $HUD

var player_x := 0.0
var target_x := 0.0
var squad_count := 5
var fire_rate := 4.5
var bullet_damage := 4.0
var distance := 0.0
var elapsed := 0.0
var score := 0
var wave := 1
var game_over := false
var screen_shake := 0.0
var muzzle_flash := 0.0

var fire_cooldown := 0.0
var gate_timer := 1.0
var enemy_timer := 2.0
var barrel_timer := 4.5
var next_pair_id := 1
var dragging := false
var last_touch_x := 0.0

# Node pools / active lists
var squad_nodes: Array[Node3D] = []
var gates: Array[Dictionary] = []
var enemies: Array[Dictionary] = []
var barrels: Array[Dictionary] = []
var bullets: Array[Dictionary] = []
var particles: Array[Dictionary] = []
var skyline_nodes: Array[Node3D] = []

# Shared PBR Materials & Meshes
var mat_armor_blue: StandardMaterial3D
var mat_armor_white: StandardMaterial3D
var mat_visor_cyan: StandardMaterial3D
var mat_gun_metal: StandardMaterial3D
var mat_enemy_red: StandardMaterial3D
var mat_boss_purple: StandardMaterial3D
var mat_enemy_visor: StandardMaterial3D
var mat_barrel_orange: StandardMaterial3D
var mat_barrel_glow: StandardMaterial3D
var mat_bullet: StandardMaterial3D
var mat_rail: StandardMaterial3D
var mat_tower: StandardMaterial3D
var mat_neon_cyan: StandardMaterial3D
var holo_shader: Shader

var mesh_capsule_body: CapsuleMesh
var mesh_sphere_head: SphereMesh
var mesh_box_rifle: BoxMesh
var mesh_box_visor: BoxMesh
var mesh_cyl_barrel: CylinderMesh
var mesh_bullet: CapsuleMesh
var mesh_particle: SphereMesh

var soldier_scene: PackedScene
var enemy_scene: PackedScene

# HUD labels
var lbl_squad: Label
var lbl_score: Label
var lbl_wave: Label
var game_over_panel: PanelContainer

func _ready() -> void:
	_init_materials_and_meshes()
	_build_environment_props()
	_build_hud()
	_reset_game()

func _init_materials_and_meshes() -> void:
	holo_shader = load("res://shaders/holo_gate.gdshader")
	soldier_scene = load("res://assets/models/Soldier.glb")
	enemy_scene = load("res://assets/models/RobotExpressive.glb")

	mat_armor_blue = _make_pbr(Color(0.12, 0.56, 0.98), 0.72, 0.25)
	mat_armor_white = _make_pbr(Color(0.86, 0.90, 0.96), 0.80, 0.22)
	mat_visor_cyan = _make_emissive(Color(0.25, 0.95, 1.0), 2.8)
	mat_gun_metal = _make_pbr(Color(0.16, 0.19, 0.24), 0.90, 0.28)
	mat_enemy_red = _make_pbr(Color(0.82, 0.14, 0.18), 0.68, 0.30)
	mat_boss_purple = _make_pbr(Color(0.58, 0.08, 0.36), 0.78, 0.22)
	mat_enemy_visor = _make_emissive(Color(1.0, 0.18, 0.12), 3.2)
	mat_barrel_orange = _make_pbr(Color(0.92, 0.48, 0.10), 0.65, 0.30)
	mat_barrel_glow = _make_emissive(Color(1.0, 0.82, 0.20), 2.6)
	mat_bullet = _make_emissive(Color(1.0, 0.90, 0.25), 3.6)
	mat_rail = _make_pbr(Color(0.18, 0.22, 0.30), 0.88, 0.24)
	mat_tower = _make_pbr(Color(0.08, 0.10, 0.16), 0.70, 0.38)
	mat_neon_cyan = _make_emissive(Color(0.18, 0.78, 1.0), 2.4)

	mesh_capsule_body = CapsuleMesh.new()
	mesh_capsule_body.radius = 0.20
	mesh_capsule_body.height = 0.72

	mesh_sphere_head = SphereMesh.new()
	mesh_sphere_head.radius = 0.17
	mesh_sphere_head.height = 0.34

	mesh_box_rifle = BoxMesh.new()
	mesh_box_rifle.size = Vector3(0.09, 0.11, 0.50)

	mesh_box_visor = BoxMesh.new()
	mesh_box_visor.size = Vector3(0.24, 0.08, 0.10)

	mesh_cyl_barrel = CylinderMesh.new()
	mesh_cyl_barrel.top_radius = 0.46
	mesh_cyl_barrel.bottom_radius = 0.46
	mesh_cyl_barrel.height = 1.15

	mesh_bullet = CapsuleMesh.new()
	mesh_bullet.radius = 0.065
	mesh_bullet.height = 0.55

	mesh_particle = SphereMesh.new()
	mesh_particle.radius = 0.10
	mesh_particle.height = 0.20

func _make_pbr(col: Color, metallic: float, roughness: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.metallic = metallic
	m.roughness = roughness
	return m

func _make_emissive(col: Color, energy: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.emission_enabled = true
	m.emission = col
	m.emission_energy_multiplier = energy
	return m

func _build_environment_props() -> void:
	# Side metallic guardrails
	for side in [-1, 1]:
		var rail := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = Vector3(0.32, 0.52, 130.0)
		rail.mesh = bm
		rail.material_override = mat_rail
		rail.position = Vector3(side * (TRACK_HALF_WIDTH + 0.32), 0.26, -45.0)
		world_root.add_child(rail)

	# Scrolling skyline towers & light pylons
	for i in range(10):
		var group := Node3D.new()
		group.position = Vector3(0, 0, 12.0 - i * 14.0)
		for side in [-1, 1]:
			var h := 7.0 + float((i * 5 + (3 if side > 0 else 1)) % 12)
			var tower := MeshInstance3D.new()
			var tm := BoxMesh.new()
			tm.size = Vector3(3.0, h, 3.0)
			tower.mesh = tm
			tower.material_override = mat_tower
			tower.position = Vector3(side * (TRACK_HALF_WIDTH + 6.5 + float((i * 3) % 4)), h * 0.5 - 4.0, 0)
			group.add_child(tower)

			var strip := MeshInstance3D.new()
			var sm := BoxMesh.new()
			sm.size = Vector3(0.12, h * 0.55, 0.32)
			strip.mesh = sm
			strip.material_override = mat_neon_cyan
			strip.position = Vector3(tower.position.x - side * 1.52, h * 0.5 - 2.2, 0)
			group.add_child(strip)

			var pylon := MeshInstance3D.new()
			var pm := CylinderMesh.new()
			pm.top_radius = 0.07
			pm.bottom_radius = 0.09
			pm.height = 2.6
			pylon.mesh = pm
			pylon.material_override = mat_rail
			pylon.position = Vector3(side * (TRACK_HALF_WIDTH + 0.55), 1.3, 0)
			group.add_child(pylon)

			var lamp := MeshInstance3D.new()
			var lm := SphereMesh.new()
			lm.radius = 0.16
			lm.height = 0.22
			lamp.mesh = lm
			lamp.material_override = mat_neon_cyan
			lamp.position = Vector3(pylon.position.x, 2.65, 0)
			group.add_child(lamp)
		world_root.add_child(group)
		skyline_nodes.append(group)

func _build_hud() -> void:
	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	hud.add_child(root)

	# Top-left glass card
	var left_card := _make_glass_card(Color(0.15, 0.78, 1.0))
	left_card.position = Vector2(24, 52)
	left_card.custom_minimum_size = Vector2(270, 108)
	root.add_child(left_card)

	var left_vb := VBoxContainer.new()
	left_card.add_child(left_vb)
	lbl_squad = _make_hud_label("SQUAD: 5", 32, Color(0.35, 0.90, 1.0))
	lbl_score = _make_hud_label("SCORE: 0", 26, Color(1.0, 0.90, 0.35))
	left_vb.add_child(lbl_squad)
	left_vb.add_child(lbl_score)

	# Top-right glass card
	var right_card := _make_glass_card(Color(1.0, 0.28, 0.38))
	right_card.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	right_card.offset_left = -220
	right_card.offset_right = -24
	right_card.offset_top = 52
	right_card.offset_bottom = 118
	root.add_child(right_card)

	lbl_wave = _make_hud_label("WAVE 1", 30, Color(0.96, 0.97, 1.0))
	lbl_wave.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	right_card.add_child(lbl_wave)

	# Game Over overlay
	game_over_panel = _make_glass_card(Color(1.0, 0.22, 0.28))
	game_over_panel.set_anchors_preset(Control.PRESET_CENTER)
	game_over_panel.offset_left = -240
	game_over_panel.offset_right = 240
	game_over_panel.offset_top = -100
	game_over_panel.offset_bottom = 100
	game_over_panel.visible = false
	root.add_child(game_over_panel)

	var go_vb := VBoxContainer.new()
	go_vb.alignment = BoxContainer.ALIGNMENT_CENTER
	game_over_panel.add_child(go_vb)
	var go_title := _make_hud_label("GAME OVER", 48, Color(1.0, 0.28, 0.32))
	go_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var go_sub := _make_hud_label("TAP TO RESTART", 26, Color(0.95, 0.97, 1.0))
	go_sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	go_vb.add_child(go_title)
	go_vb.add_child(go_sub)

func _make_glass_card(accent: Color) -> PanelContainer:
	var p := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.04, 0.06, 0.13, 0.78)
	sb.border_color = accent
	sb.border_width_top = 4
	sb.corner_radius_top_left = 12
	sb.corner_radius_top_right = 12
	sb.corner_radius_bottom_left = 12
	sb.corner_radius_bottom_right = 12
	sb.content_margin_left = 18
	sb.content_margin_right = 18
	sb.content_margin_top = 12
	sb.content_margin_bottom = 12
	p.add_theme_stylebox_override("panel", sb)
	return p

func _make_hud_label(text: String, font_size: int, col: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", font_size)
	l.add_theme_color_override("font_color", col)
	l.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85))
	l.add_theme_constant_override("outline_size", 4)
	return l

func _reset_game() -> void:
	for g in gates: g["node"].queue_free()
	for e in enemies: e["node"].queue_free()
	for b in barrels: b["node"].queue_free()
	for bl in bullets: bl["node"].queue_free()
	for p in particles: p["node"].queue_free()
	gates.clear()
	enemies.clear()
	barrels.clear()
	bullets.clear()
	particles.clear()

	player_x = 0.0
	target_x = 0.0
	squad_count = 5
	fire_rate = 4.5
	bullet_damage = 4.0
	distance = 0.0
	score = 0
	wave = 1
	game_over = false
	screen_shake = 0.0
	muzzle_flash = 0.0
	fire_cooldown = 0.0
	gate_timer = 1.0
	enemy_timer = 2.0
	barrel_timer = 4.5
	game_over_panel.visible = false
	_sync_squad_visuals()
	_update_hud()

func _input(event: InputEvent) -> void:
	if event is InputEventScreenTouch:
		if event.pressed:
			dragging = true
			last_touch_x = event.position.x
			if game_over:
				_reset_game()
		else:
			dragging = false
	elif event is InputEventScreenDrag and dragging and not game_over:
		var vw := get_viewport().get_visible_rect().size.x
		if vw > 0:
			var dx: float = (event.position.x - last_touch_x) / vw
			target_x = clampf(target_x + dx * (TRACK_HALF_WIDTH * 2.4), -TRACK_HALF_WIDTH + 0.75, TRACK_HALF_WIDTH - 0.75)
			last_touch_x = event.position.x

func _squad_offset(idx: int) -> Vector2:
	if idx == 0:
		return Vector2.ZERO
	var r := 0.44 * sqrt(float(idx))
	var theta := float(idx) * 2.39996323
	return Vector2(cos(theta) * r, sin(theta) * r * 0.85)

func _play_loop_anim(node: Node, preferred: String) -> void:
	var ap := node.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if not ap:
		return
	var anim_name := preferred
	if not ap.has_animation(anim_name):
		var list := ap.get_animation_list()
		if list.is_empty():
			return
		anim_name = list[0]
	var anim := ap.get_animation(anim_name)
	if anim:
		anim.loop_mode = Animation.LOOP_LINEAR
	ap.play(anim_name)
	ap.seek(randf_range(0.0, anim.length if anim else 0.5), true)

func _create_trooper_node() -> Node3D:
	var n := Node3D.new()
	if soldier_scene:
		var model := soldier_scene.instantiate() as Node3D
		model.scale = Vector3.ONE * 0.72
		model.rotation_degrees.y = 180.0
		n.add_child(model)
		_play_loop_anim(model, "Run")
	else:
		var body := MeshInstance3D.new()
		body.mesh = mesh_capsule_body
		body.material_override = mat_armor_blue
		body.position = Vector3(0, 0.45, 0)
		n.add_child(body)
	return n

func _sync_squad_visuals() -> void:
	var target_vis := mini(squad_count, 25)
	while squad_nodes.size() < target_vis:
		var n := _create_trooper_node()
		world_root.add_child(n)
		squad_nodes.append(n)
	while squad_nodes.size() > target_vis:
		var n: Node3D = squad_nodes.pop_back()
		n.queue_free()

func _gate_label(op: GateOp, val: int) -> String:
	match op:
		GateOp.ADD_SQUAD: return "+%d" % val
		GateOp.MUL_SQUAD: return "×%d" % val
		GateOp.SUB_SQUAD: return "-%d" % val
		GateOp.DIV_SQUAD: return "÷%d" % val
		GateOp.FIRE_RATE: return "FIRE+"
		GateOp.DAMAGE: return "DMG+"
	return "+1"

func _spawn_gate_pair() -> void:
	var pid := next_pair_id
	next_pair_id += 1
	var left_good := randi() % 2 == 0
	for side in [-1, 1]:
		var is_good: bool = (side < 0 and left_good) or (side > 0 and not left_good) or (randi() % 4 == 0)
		var op: GateOp
		var val := 1
		if is_good:
			var roll := randi() % 10
			if roll <= 3:
				op = GateOp.ADD_SQUAD
				val = randi_range(3, 8 + wave)
			elif roll <= 5:
				op = GateOp.MUL_SQUAD
				val = 2
			elif roll <= 7:
				op = GateOp.FIRE_RATE
			else:
				op = GateOp.DAMAGE
		else:
			if randi() % 3 == 0:
				op = GateOp.DIV_SQUAD
				val = 2
			else:
				op = GateOp.SUB_SQUAD
				val = randi_range(3, 6 + wave)

		var root := Node3D.new()
		root.position = Vector3(side * 2.05, 0, -58.0)

		var col := Color(0.12, 0.72, 1.0, 0.42) if is_good else Color(1.0, 0.18, 0.24, 0.42)
		var field := MeshInstance3D.new()
		var qm := QuadMesh.new()
		qm.size = Vector2(3.7, 2.5)
		field.mesh = qm
		var sm := ShaderMaterial.new()
		sm.shader = holo_shader
		sm.set_shader_parameter("gate_color", col)
		field.material_override = sm
		field.position = Vector3(0, 1.3, 0)
		field.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(field)

		for px in [-1.9, 1.9]:
			var pillar := MeshInstance3D.new()
			var pm := CylinderMesh.new()
			pm.top_radius = 0.10
			pm.bottom_radius = 0.10
			pm.height = 2.65
			pillar.mesh = pm
			pillar.material_override = mat_armor_white
			pillar.position = Vector3(px, 1.32, 0)
			root.add_child(pillar)

		var lbl := Label3D.new()
		lbl.text = _gate_label(op, val)
		lbl.font_size = 110
		lbl.outline_size = 18
		lbl.position = Vector3(0, 1.4, 0.15)
		root.add_child(lbl)

		world_root.add_child(root)
		gates.append({
			"node": root, "x": root.position.x, "z": -58.0,
			"op": op, "val": val, "pair_id": pid,
			"is_good": is_good, "triggered": false
		})

func _spawn_enemy_wave() -> void:
	var is_boss := (wave % 3 == 0)
	var count := 1 if is_boss else mini(18, 4 + wave * 2)
	var center_x := randf_range(-1.8, 1.8)
	for i in range(count):
		var root := Node3D.new()
		var ex: float = center_x if is_boss else clampf(center_x + randf_range(-1.9, 1.9), -TRACK_HALF_WIDTH + 0.6, TRACK_HALF_WIDTH - 0.6)
		var ez := -62.0 if is_boss else -56.0 - randf_range(0.0, 6.5)
		var sc := 2.0 if is_boss else 1.0
		root.position = Vector3(ex, 0, ez)
		root.scale = Vector3.ONE * sc

		if enemy_scene:
			var model := enemy_scene.instantiate() as Node3D
			model.scale = Vector3.ONE * 0.34
			root.add_child(model)
			_play_loop_anim(model, "Running")
		else:
			var body := MeshInstance3D.new()
			body.mesh = mesh_capsule_body
			body.material_override = mat_boss_purple if is_boss else mat_enemy_red
			body.position = Vector3(0, 0.5, 0)
			root.add_child(body)

		world_root.add_child(root)
		var max_hp := (85.0 + wave * 45.0) if is_boss else (8.0 + wave * 3.5)
		enemies.append({
			"node": root, "x": ex, "z": ez, "radius": 1.05 if is_boss else 0.45,
			"hp": max_hp, "max_hp": max_hp, "speed": 2.0 if is_boss else (2.8 + minf(3.5, wave * 0.25)),
			"is_boss": is_boss, "alive": true
		})
	wave += 1
	_update_hud()

func _spawn_barrel() -> void:
	var root := Node3D.new()
	var bx := randf_range(-TRACK_HALF_WIDTH + 1.0, TRACK_HALF_WIDTH - 1.0)
	root.position = Vector3(bx, 0, -54.0)

	var cyl := MeshInstance3D.new()
	cyl.mesh = mesh_cyl_barrel
	cyl.material_override = mat_barrel_orange
	cyl.position = Vector3(0, 0.58, 0)
	root.add_child(cyl)

	var ring := MeshInstance3D.new()
	var rm := CylinderMesh.new()
	rm.top_radius = 0.49
	rm.bottom_radius = 0.49
	rm.height = 0.18
	ring.mesh = rm
	ring.material_override = mat_barrel_glow
	ring.position = Vector3(0, 0.58, 0)
	root.add_child(ring)

	var hp := 18.0 + wave * 8.0
	var lbl := Label3D.new()
	lbl.text = str(int(ceil(hp)))
	lbl.font_size = 76
	lbl.outline_size = 14
	lbl.position = Vector3(0, 1.5, 0.1)
	root.add_child(lbl)

	world_root.add_child(root)
	barrels.append({
		"node": root, "lbl": lbl, "x": bx, "z": -54.0, "hp": hp,
		"op": GateOp.ADD_SQUAD if randi() % 2 == 0 else GateOp.DAMAGE,
		"val": randi_range(3, 6), "alive": true
	})

func _spawn_burst(pos: Vector3, col: Color, count: int) -> void:
	var mat := _make_emissive(col, 2.8)
	for i in range(count):
		var m := MeshInstance3D.new()
		m.mesh = mesh_particle
		m.material_override = mat
		m.position = pos
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		world_root.add_child(m)
		particles.append({
			"node": m,
			"vel": Vector3(randf_range(-3.5, 3.5), randf_range(2.2, 6.0), randf_range(-3.5, 3.5)),
			"life": randf_range(0.25, 0.55)
		})

func _apply_gate(op: GateOp, val: int) -> void:
	match op:
		GateOp.ADD_SQUAD: squad_count += val
		GateOp.MUL_SQUAD: squad_count *= val
		GateOp.SUB_SQUAD: squad_count -= val
		GateOp.DIV_SQUAD: squad_count = maxi(0, squad_count / maxi(1, val))
		GateOp.FIRE_RATE: fire_rate = minf(16.0, fire_rate + 1.25)
		GateOp.DAMAGE: bullet_damage += 2.0
	squad_count = clampi(squad_count, 0, 250)
	if squad_count <= 0:
		game_over = true
		game_over_panel.visible = true
	_sync_squad_visuals()
	_update_hud()

func _fire_bullets() -> void:
	var streams := mini(squad_count, 12)
	var dmg_scale := float(squad_count) / float(maxi(1, streams))
	muzzle_flash = 1.0
	for i in range(streams):
		var off := _squad_offset(i)
		var m := MeshInstance3D.new()
		m.mesh = mesh_bullet
		m.material_override = mat_bullet
		m.rotation_degrees.x = 90.0
		m.position = Vector3(player_x + off.x, 0.62, off.y - 0.55)
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		world_root.add_child(m)
		bullets.append({"node": m, "x": m.position.x, "z": m.position.z, "dmg": bullet_damage * dmg_scale, "alive": true})

func _update_hud() -> void:
	lbl_squad.text = "SQUAD: %d" % squad_count
	lbl_score.text = "SCORE: %d" % score
	lbl_wave.text = "WAVE %d" % wave

func _process(delta: float) -> void:
	var dt := minf(delta, 0.05)
	elapsed += dt
	screen_shake = maxf(0.0, screen_shake - dt * 3.8)
	muzzle_flash = maxf(0.0, muzzle_flash - dt * 14.0)

	# Particles
	for i in range(particles.size() - 1, -1, -1):
		var p := particles[i]
		p["life"] -= dt
		if p["life"] <= 0.0:
			p["node"].queue_free()
			particles.remove_at(i)
		else:
			p["vel"].y -= 14.0 * dt
			p["node"].position += p["vel"] * dt

	if game_over:
		return

	player_x = lerpf(player_x, target_x, minf(1.0, dt * 16.0))
	distance += TRACK_SPEED * dt

	# Scroll highway shader & skyline
	var hmat := highway.mesh.material as ShaderMaterial
	if hmat:
		hmat.set_shader_parameter("scroll_dist", distance)

	for s in skyline_nodes:
		s.position.z += TRACK_SPEED * 0.85 * dt
		if s.position.z > 16.0:
			s.position.z -= 140.0

	# Camera follow + shake
	var sx := sin(elapsed * 55.0) * screen_shake * 0.22
	var sy := cos(elapsed * 47.0) * screen_shake * 0.16
	camera.position = Vector3(player_x * 0.36 + sx, 7.6 + sy, 9.5)
	camera.look_at(Vector3(player_x * 0.20, 0.9, -11.5), Vector3.UP)

	# Position squad soldiers (skeletal Run animation handles bobbing)
	for i in range(squad_nodes.size()):
		var off := _squad_offset(i)
		squad_nodes[i].position = Vector3(player_x + off.x, 0.0, off.y)

	# Spawners
	gate_timer -= dt
	if gate_timer <= 0.0:
		_spawn_gate_pair()
		gate_timer = 3.4
	enemy_timer -= dt
	if enemy_timer <= 0.0:
		_spawn_enemy_wave()
		enemy_timer = 4.2
	barrel_timer -= dt
	if barrel_timer <= 0.0:
		_spawn_barrel()
		barrel_timer = 5.5

	fire_cooldown -= dt
	if fire_cooldown <= 0.0 and squad_count > 0:
		_fire_bullets()
		fire_cooldown = 1.0 / fire_rate

	# Bullets
	for i in range(bullets.size() - 1, -1, -1):
		var b := bullets[i]
		b["z"] -= 38.0 * dt
		b["node"].position.z = b["z"]
		if b["z"] < -68.0 or not b["alive"]:
			b["node"].queue_free()
			bullets.remove_at(i)

	# Gates
	for i in range(gates.size() - 1, -1, -1):
		var g := gates[i]
		g["z"] += TRACK_SPEED * dt
		g["node"].position.z = g["z"]
		if not g["triggered"] and g["z"] >= -0.4 and g["z"] <= 0.9 and absf(player_x - g["x"]) <= 1.95:
			var pid: int = g["pair_id"]
			for other in gates:
				if other["pair_id"] == pid:
					other["triggered"] = true
					other["node"].visible = false
			_apply_gate(g["op"], g["val"])
			_spawn_burst(Vector3(player_x, 1.0, 0.0), Color(0.2, 0.8, 1.0) if g["is_good"] else Color(1.0, 0.2, 0.25), 14)
			screen_shake = maxf(screen_shake, 0.25 if g["is_good"] else 0.45)
		if g["z"] > 6.0:
			g["node"].queue_free()
			gates.remove_at(i)

	# Barrels
	for i in range(barrels.size() - 1, -1, -1):
		var br := barrels[i]
		br["z"] += TRACK_SPEED * dt
		br["node"].position.z = br["z"]
		for b in bullets:
			if not b["alive"]: continue
			if Vector2(b["x"] - br["x"], b["z"] - br["z"]).length_squared() <= 0.85:
				b["alive"] = false
				br["hp"] -= b["dmg"]
				br["lbl"].text = str(maxi(0, int(ceil(br["hp"]))))
				if br["hp"] <= 0.0:
					br["alive"] = false
					score += 25
					_apply_gate(br["op"], br["val"])
					_spawn_burst(Vector3(br["x"], 0.8, br["z"]), Color(1.0, 0.78, 0.2), 16)
					screen_shake = maxf(screen_shake, 0.35)
					break
		if not br["alive"] or br["z"] > 5.0:
			br["node"].queue_free()
			barrels.remove_at(i)

	# Enemies
	for i in range(enemies.size() - 1, -1, -1):
		var e := enemies[i]
		e["z"] += (TRACK_SPEED + e["speed"]) * dt
		if e["z"] > -16.0:
			e["x"] += clampf(player_x - e["x"], -2.5, 2.5) * dt
		e["node"].position = Vector3(e["x"], absf(sin(elapsed * 8.5 + e["x"])) * 0.1, e["z"])

		for b in bullets:
			if not b["alive"]: continue
			var hr: float = e["radius"] + 0.25
			if Vector2(b["x"] - e["x"], b["z"] - e["z"]).length_squared() <= hr * hr:
				b["alive"] = false
				e["hp"] -= b["dmg"]
				if e["hp"] <= 0.0:
					e["alive"] = false
					score += 150 if e["is_boss"] else 10
					_update_hud()
					_spawn_burst(Vector3(e["x"], 0.8, e["z"]), Color(1.0, 0.25, 0.25), 24 if e["is_boss"] else 8)
					if e["is_boss"]: screen_shake = maxf(screen_shake, 0.65)
					break

		if e["alive"] and e["z"] >= -0.8 and e["z"] <= 1.2:
			var sr := 0.65 + minf(1.3, sqrt(float(squad_count)) * 0.22)
			if absf(e["x"] - player_x) <= sr + e["radius"]:
				e["alive"] = false
				var loss := maxi(5, squad_count / 2) if e["is_boss"] else 1
				squad_count = maxi(0, squad_count - loss)
				_spawn_burst(Vector3(e["x"], 0.7, 0.0), Color(0.2, 0.7, 1.0), 10)
				screen_shake = maxf(screen_shake, 0.75 if e["is_boss"] else 0.30)
				if squad_count <= 0:
					game_over = true
					game_over_panel.visible = true
				_sync_squad_visuals()
				_update_hud()

		if not e["alive"] or e["z"] > 5.0:
			e["node"].queue_free()
			enemies.remove_at(i)
