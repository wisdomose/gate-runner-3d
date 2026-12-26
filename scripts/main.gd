extends Node3D

const TRACK_HALF_WIDTH := 4.2
const TRACK_SPEED := 11.5
const WATER_Y := 0.035

enum GateOp { ADD_SQUAD, MUL_SQUAD, SUB_SQUAD, DIV_SQUAD, FIRE_RATE, DAMAGE }

@onready var camera: Camera3D = $Camera3D
@onready var sun_light: DirectionalLight3D = $SunLight
@onready var desert_ground: MeshInstance3D = $DesertGround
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
var dust_timer := 0.0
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
var dust_puffs: Array[Dictionary] = []
var canyon_chunks: Array[Node3D] = []

# Special scene elements for the 12 rendering techniques
var squad_flag_root: Node3D
var water_flat_node: Node3D
var water_flat_mat: ShaderMaterial
var refl_viewport: SubViewport
var refl_camera: Camera3D
var god_rays_node: MeshInstance3D
var muzzle_light: OmniLight3D
var muzzle_plumes: Array[MeshInstance3D] = []

# Shaders & Materials
var shader_cliff: Shader
var shader_metal: Shader
var shader_flag: Shader
var shader_water: Shader
var shader_god_rays: Shader
var shader_dust: Shader
var shader_fire: Shader
var shader_holo: Shader
var shader_ao: Shader

var mat_cliff_red: ShaderMaterial
var mat_cliff_ochre: ShaderMaterial
var mat_gate_metal: ShaderMaterial
var mat_barrel_metal: ShaderMaterial
var mat_flag_crimson: ShaderMaterial
var mat_flag_outpost: ShaderMaterial
var mat_contact_ao: ShaderMaterial
var mat_fire_plume: ShaderMaterial
var mat_bullet_glow: StandardMaterial3D
var mat_barrel_ring: StandardMaterial3D
var mat_fallback_trooper: StandardMaterial3D
var mat_fallback_enemy: StandardMaterial3D

# Shared Meshes
var mesh_cliff_block: BoxMesh
var mesh_boulder: SphereMesh
var mesh_flag_cloth: PlaneMesh
var mesh_flag_pole: CylinderMesh
var mesh_contact_ao: QuadMesh
var mesh_dust_quad: QuadMesh
var mesh_fire_quad: QuadMesh
var mesh_cyl_barrel: CylinderMesh
var mesh_bullet: CapsuleMesh
var mesh_capsule_fallback: CapsuleMesh

var soldier_scene: PackedScene
var enemy_scene: PackedScene
var enhanced_mat_cache: Dictionary = {}

# HUD labels
var lbl_squad: Label
var lbl_score: Label
var lbl_wave: Label
var game_over_panel: PanelContainer

func _ready() -> void:
	# Aim sun from ahead-right horizon toward the player so long soft shadows cast backward
	# and backlit Subsurface Scattering + Fresnel Rim Light blaze across every silhouette
	sun_light.position = Vector3(14.0, 18.0, -48.0)
	sun_light.look_at(Vector3(14.0 - 2.2, 18.0 - 3.4, -48.0 + 9.1), Vector3.UP)

	_init_shaders_and_meshes()
	_setup_planar_reflection()
	_build_canyon_environment()
	_build_squad_flag_and_muzzle_fx()
	_build_hud()
	_reset_game()

func _init_shaders_and_meshes() -> void:
	shader_cliff = load("res://shaders/canyon_cliff.gdshader")
	shader_metal = load("res://shaders/weathered_metal.gdshader")
	shader_flag = load("res://shaders/battle_flag.gdshader")
	shader_water = load("res://shaders/water_flat.gdshader")
	shader_god_rays = load("res://shaders/god_rays.gdshader")
	shader_dust = load("res://shaders/dust_cloud.gdshader")
	shader_fire = load("res://shaders/fire_plume.gdshader")
	shader_holo = load("res://shaders/holo_gate.gdshader")
	shader_ao = load("res://shaders/contact_ao.gdshader")

	soldier_scene = load("res://assets/models/Soldier.glb")
	enemy_scene = load("res://assets/models/RobotExpressive.glb")

	mat_cliff_red = ShaderMaterial.new()
	mat_cliff_red.shader = shader_cliff
	mat_cliff_red.set_shader_parameter("rock_tint", Vector3(0.62, 0.25, 0.12))

	mat_cliff_ochre = ShaderMaterial.new()
	mat_cliff_ochre.shader = shader_cliff
	mat_cliff_ochre.set_shader_parameter("rock_tint", Vector3(0.56, 0.30, 0.15))

	mat_gate_metal = ShaderMaterial.new()
	mat_gate_metal.shader = shader_metal
	mat_gate_metal.set_shader_parameter("paint_color", Vector3(0.28, 0.34, 0.38))
	mat_gate_metal.set_shader_parameter("rust_color", Vector3(0.36, 0.16, 0.07))
	mat_gate_metal.set_shader_parameter("chrome_amount", 0.65)

	mat_barrel_metal = ShaderMaterial.new()
	mat_barrel_metal.shader = shader_metal
	mat_barrel_metal.set_shader_parameter("paint_color", Vector3(0.84, 0.36, 0.08))
	mat_barrel_metal.set_shader_parameter("rust_color", Vector3(0.32, 0.12, 0.05))
	mat_barrel_metal.set_shader_parameter("chrome_amount", 0.48)

	mat_flag_crimson = ShaderMaterial.new()
	mat_flag_crimson.shader = shader_flag
	mat_flag_crimson.set_shader_parameter("flag_color", Vector3(0.88, 0.11, 0.08))
	mat_flag_crimson.set_shader_parameter("sss_color", Vector3(1.0, 0.45, 0.08))

	mat_flag_outpost = ShaderMaterial.new()
	mat_flag_outpost.shader = shader_flag
	mat_flag_outpost.set_shader_parameter("flag_color", Vector3(0.92, 0.42, 0.08))
	mat_flag_outpost.set_shader_parameter("sss_color", Vector3(1.0, 0.72, 0.20))

	mat_contact_ao = ShaderMaterial.new()
	mat_contact_ao.shader = shader_ao
	mat_contact_ao.set_shader_parameter("strength", 0.54)

	mat_fire_plume = ShaderMaterial.new()
	mat_fire_plume.shader = shader_fire
	mat_fire_plume.set_shader_parameter("intensity", 4.4)

	mat_bullet_glow = _make_emissive(Color(1.0, 0.76, 0.24), 4.2)
	mat_barrel_ring = _make_emissive(Color(1.0, 0.58, 0.12), 3.2)
	mat_fallback_trooper = _make_pbr(Color(0.68, 0.58, 0.42), 0.45, 0.45)
	mat_fallback_enemy = _make_pbr(Color(0.76, 0.18, 0.14), 0.75, 0.28)

	mesh_cliff_block = BoxMesh.new()
	mesh_cliff_block.size = Vector3(1.0, 1.0, 1.0)
	mesh_cliff_block.subdivide_width = 4
	mesh_cliff_block.subdivide_height = 4
	mesh_cliff_block.subdivide_depth = 4

	mesh_boulder = SphereMesh.new()
	mesh_boulder.radius = 0.75
	mesh_boulder.height = 1.15
	mesh_boulder.radial_segments = 14
	mesh_boulder.rings = 8

	mesh_flag_cloth = PlaneMesh.new()
	mesh_flag_cloth.size = Vector2(1.45, 0.92)
	mesh_flag_cloth.subdivide_width = 14
	mesh_flag_cloth.subdivide_depth = 6
	mesh_flag_cloth.orientation = PlaneMesh.FACE_Z

	mesh_flag_pole = CylinderMesh.new()
	mesh_flag_pole.top_radius = 0.032
	mesh_flag_pole.bottom_radius = 0.045
	mesh_flag_pole.height = 2.6

	mesh_contact_ao = QuadMesh.new()
	mesh_contact_ao.size = Vector2(1.0, 1.0)
	mesh_contact_ao.orientation = PlaneMesh.FACE_Y

	mesh_dust_quad = QuadMesh.new()
	mesh_dust_quad.size = Vector2(1.0, 1.0)

	mesh_fire_quad = QuadMesh.new()
	mesh_fire_quad.size = Vector2(0.85, 1.15)

	mesh_cyl_barrel = CylinderMesh.new()
	mesh_cyl_barrel.top_radius = 0.48
	mesh_cyl_barrel.bottom_radius = 0.48
	mesh_cyl_barrel.height = 1.18

	mesh_bullet = CapsuleMesh.new()
	mesh_bullet.radius = 0.07
	mesh_bullet.height = 0.62

	mesh_capsule_fallback = CapsuleMesh.new()
	mesh_capsule_fallback.radius = 0.20
	mesh_capsule_fallback.height = 0.72

func _make_pbr(col: Color, metallic: float, roughness: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.metallic = metallic
	m.roughness = roughness
	m.rim_enabled = true
	m.rim = 0.85
	m.rim_tint = 0.55
	return m

func _make_emissive(col: Color, energy: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.emission_enabled = true
	m.emission = col
	m.emission_energy_multiplier = energy
	return m

func _setup_planar_reflection() -> void:
	# 7. Planar Reflection: lightweight mirrored SubViewport sharing the main 3D world
	refl_viewport = SubViewport.new()
	refl_viewport.size = Vector2i(270, 480)
	refl_viewport.render_target_update_mode = SubViewport.UPDATE_DISABLED
	refl_viewport.msaa_3d = Viewport.MSAA_DISABLED
	refl_viewport.positional_shadow_atlas_size = 0
	refl_viewport.use_occlusion_culling = false
	add_child(refl_viewport)

	refl_camera = Camera3D.new()
	refl_camera.fov = camera.fov
	refl_camera.far = 120.0
	refl_camera.cull_mask = 1 # Render everything on layer 1 (excludes water flat on layer 2)
	refl_viewport.add_child(refl_camera)

	# Flooded shallow canyon water flat with Planar Reflection + 8. Water Caustics
	water_flat_node = Node3D.new()
	water_flat_node.position = Vector3(0.0, 0.0, -48.0)

	var water_mesh := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(18.0, 32.0)
	water_mesh.mesh = pm
	water_flat_mat = ShaderMaterial.new()
	water_flat_mat.shader = shader_water
	water_flat_mat.set_shader_parameter("reflection_tex", refl_viewport.get_texture())
	water_mesh.material_override = water_flat_mat
	water_mesh.position = Vector3(0.0, WATER_Y, 0.0)
	water_mesh.layers = 2
	water_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	water_flat_node.add_child(water_mesh)

	# Sunken desert boulders beneath the shallow water so caustics ripple over them
	for i in range(8):
		var rock := MeshInstance3D.new()
		rock.mesh = mesh_boulder
		rock.material_override = mat_cliff_ochre
		var rx: float = (-4.8 - float(i % 3) * 1.4) if (i % 2 == 0) else (4.8 + float(i % 3) * 1.4)
		var rz: float = -13.0 + float(i) * 3.6
		rock.position = Vector3(rx, -0.22, rz)
		rock.scale = Vector3(1.1 + float(i % 3) * 0.4, 0.45, 1.0 + float((i + 1) % 3) * 0.35)
		rock.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		water_flat_node.add_child(rock)

	world_root.add_child(water_flat_node)

func _build_canyon_environment() -> void:
	# 10. Volumetric Fog Sunbeams / God Rays anchored to the glowing horizon sun
	god_rays_node = MeshInstance3D.new()
	var gm := QuadMesh.new()
	gm.size = Vector2(125.0, 95.0)
	god_rays_node.mesh = gm
	var gmat := ShaderMaterial.new()
	gmat.shader = shader_god_rays
	gmat.set_shader_parameter("sun_color", Vector3(1.0, 0.80, 0.44))
	gmat.set_shader_parameter("ray_intensity", 0.58)
	god_rays_node.material_override = gmat
	god_rays_node.position = Vector3(24.0, 26.0, -120.0)
	god_rays_node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	world_root.add_child(god_rays_node)

	# Layered red-ochre canyon mesas, craggy rock cliffs, and cracked roadside boulders
	for i in range(11):
		var group := Node3D.new()
		group.position = Vector3(0.0, 0.0, 14.0 - float(i) * 14.0)
		for side in [-1, 1]:
			var s_f := float(side)
			var h_main := 9.0 + float((i * 5 + (4 if side > 0 else 1)) % 11)
			var w_main := 7.5 + float((i * 3) % 4)
			var cliff := MeshInstance3D.new()
			cliff.mesh = mesh_cliff_block
			cliff.material_override = mat_cliff_red if ((i + side) % 2 == 0) else mat_cliff_ochre
			cliff.scale = Vector3(w_main, h_main, 12.5)
			cliff.position = Vector3(s_f * (TRACK_HALF_WIDTH + 6.5 + w_main * 0.42), h_main * 0.46 - 0.8, 0.0)
			cliff.rotation_degrees.y = s_f * float((i * 11) % 14 - 7)
			cliff.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			group.add_child(cliff)

			# Upper stepped mesa ledge for dramatic jagged Mad-Max canyon silhouette
			var ledge := MeshInstance3D.new()
			ledge.mesh = mesh_cliff_block
			ledge.material_override = mat_cliff_ochre
			ledge.scale = Vector3(w_main * 0.62, h_main * 0.48, 8.2)
			ledge.position = Vector3(cliff.position.x + s_f * 1.4, h_main * 0.92, -1.5)
			ledge.rotation_degrees.y = -s_f * 8.0
			ledge.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			group.add_child(ledge)

			# Cracked roadside boulder with normal-mapped crevices + contact AO + soft shadow
			var boulder := MeshInstance3D.new()
			boulder.mesh = mesh_boulder
			boulder.material_override = mat_cliff_red
			var bs := 1.0 + float((i * 7 + (2 if side > 0 else 0)) % 4) * 0.38
			boulder.scale = Vector3(bs * 1.25, bs * 0.85, bs)
			boulder.position = Vector3(s_f * (TRACK_HALF_WIDTH + 1.35 + float(i % 3) * 0.7), bs * 0.28, -2.5 + float(i % 3) * 2.0)
			boulder.rotation_degrees = Vector3(float((i * 17) % 20), float((i * 37) % 180), float((i * 13) % 16))
			group.add_child(boulder)

			var b_ao := _make_contact_ao_node(bs * 2.2)
			b_ao.position = Vector3(boulder.position.x, 0.02, boulder.position.z)
			group.add_child(b_ao)

		world_root.add_child(group)
		canyon_chunks.append(group)

func _build_squad_flag_and_muzzle_fx() -> void:
	# 6. Subsurface Scattering: tattered crimson battle banner carried by the lead squad soldier
	squad_flag_root = Node3D.new()
	var pole := MeshInstance3D.new()
	pole.mesh = mesh_flag_pole
	pole.material_override = mat_gate_metal
	pole.position = Vector3(0.0, 1.3, 0.0)
	squad_flag_root.add_child(pole)

	var cloth := MeshInstance3D.new()
	cloth.mesh = mesh_flag_cloth
	cloth.material_override = mat_flag_crimson
	cloth.position = Vector3(-0.72, 2.05, 0.0)
	squad_flag_root.add_child(cloth)
	world_root.add_child(squad_flag_root)

	# 11. Emissive Bloom: incandescent muzzle fire plumes + dynamic gunfire OmniLight3D
	muzzle_light = OmniLight3D.new()
	muzzle_light.light_color = Color(1.0, 0.62, 0.20)
	muzzle_light.light_energy = 0.0
	muzzle_light.omni_range = 7.5
	muzzle_light.shadow_enabled = false
	world_root.add_child(muzzle_light)

	for i in range(4):
		var plume := MeshInstance3D.new()
		plume.mesh = mesh_fire_quad
		plume.material_override = mat_fire_plume
		plume.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		plume.visible = false
		world_root.add_child(plume)
		muzzle_plumes.append(plume)

func _make_contact_ao_node(diameter: float) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	m.mesh = mesh_contact_ao
	m.material_override = mat_contact_ao
	m.scale = Vector3(diameter, 1.0, diameter)
	m.position = Vector3(0.0, 0.018, 0.0)
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return m

func _enhance_model_materials(node: Node, cast_shadows: bool, is_enemy: bool) -> void:
	# 3. Roughness split + 9. Fresnel Rim Light on imported GLB soldiers & combat mechs
	if node is MeshInstance3D:
		var mi := node as MeshInstance3D
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if cast_shadows else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		if mi.mesh:
			for s_idx in range(mi.mesh.get_surface_count()):
				var orig: Material = mi.get_active_material(s_idx)
				if orig is StandardMaterial3D:
					var key: int = orig.get_instance_id() + (100000 if is_enemy else 0)
					if not enhanced_mat_cache.has(key):
						var dup := orig.duplicate() as StandardMaterial3D
						dup.rim_enabled = true
						dup.rim = 0.90
						dup.rim_tint = 0.55
						if dup.ao_texture != null:
							dup.ao_enabled = true
							dup.ao_light_affect = 0.70
						if is_enemy:
							dup.metallic = maxf(dup.metallic, 0.62)
							dup.roughness = clampf(dup.roughness * 0.72, 0.18, 0.55)
						else:
							dup.roughness = clampf(dup.roughness * 0.85, 0.25, 0.72)
						enhanced_mat_cache[key] = dup
					mi.set_surface_override_material(s_idx, enhanced_mat_cache[key])
	for child in node.get_children():
		_enhance_model_materials(child, cast_shadows, is_enemy)

func _build_hud() -> void:
	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	hud.add_child(root)

	# Top-left desert-tactical glass card
	var left_card := _make_glass_card(Color(1.0, 0.62, 0.18))
	left_card.position = Vector2(24, 52)
	left_card.custom_minimum_size = Vector2(270, 108)
	root.add_child(left_card)

	var left_vb := VBoxContainer.new()
	left_card.add_child(left_vb)
	lbl_squad = _make_hud_label("SQUAD: 5", 32, Color(1.0, 0.88, 0.58))
	lbl_score = _make_hud_label("SCORE: 0", 26, Color(1.0, 0.64, 0.22))
	left_vb.add_child(lbl_squad)
	left_vb.add_child(lbl_score)

	# Top-right glass card
	var right_card := _make_glass_card(Color(0.95, 0.26, 0.18))
	right_card.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	right_card.offset_left = -220
	right_card.offset_right = -24
	right_card.offset_top = 52
	right_card.offset_bottom = 118
	root.add_child(right_card)

	lbl_wave = _make_hud_label("WAVE 1", 30, Color(0.98, 0.95, 0.90))
	lbl_wave.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	right_card.add_child(lbl_wave)

	# Game Over overlay
	game_over_panel = _make_glass_card(Color(1.0, 0.24, 0.16))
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
	var go_title := _make_hud_label("GAME OVER", 48, Color(1.0, 0.30, 0.20))
	go_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var go_sub := _make_hud_label("TAP TO RESTART", 26, Color(0.98, 0.94, 0.88))
	go_sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	go_vb.add_child(go_title)
	go_vb.add_child(go_sub)

func _make_glass_card(accent: Color) -> PanelContainer:
	var p := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.09, 0.06, 0.04, 0.72)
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
	l.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.88))
	l.add_theme_constant_override("outline_size", 4)
	return l

func _reset_game() -> void:
	for g in gates: g["node"].queue_free()
	for e in enemies: e["node"].queue_free()
	for b in barrels: b["node"].queue_free()
	for bl in bullets: bl["node"].queue_free()
	for p in particles: p["node"].queue_free()
	for d in dust_puffs: d["node"].queue_free()
	gates.clear()
	enemies.clear()
	barrels.clear()
	bullets.clear()
	particles.clear()
	dust_puffs.clear()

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
	dust_timer = 0.0
	water_flat_node.position.z = -52.0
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
	var r := 0.34 * sqrt(float(idx))
	var theta := float(idx) * 2.39996323
	return Vector2(cos(theta) * r, sin(theta) * r * 0.80)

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

func _create_trooper_node(idx: int) -> Node3D:
	var n := Node3D.new()
	var cast_sh := idx < 36
	if soldier_scene:
		var model := soldier_scene.instantiate() as Node3D
		model.scale = Vector3.ONE * 0.68
		n.add_child(model)
		_enhance_model_materials(model, cast_sh, false)
		_play_loop_anim(model, "Run")
	else:
		var body := MeshInstance3D.new()
		body.mesh = mesh_capsule_fallback
		body.material_override = mat_fallback_trooper
		body.position = Vector3(0.0, 0.45, 0.0)
		n.add_child(body)
	n.add_child(_make_contact_ao_node(0.86))
	return n

func _sync_squad_visuals() -> void:
	var target_vis := squad_count
	while squad_nodes.size() < target_vis:
		var n := _create_trooper_node(squad_nodes.size())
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
		root.position = Vector3(float(side) * 2.05, 0.0, -58.0)

		var col := Color(0.10, 0.82, 1.0, 0.42) if is_good else Color(1.0, 0.16, 0.16, 0.42)
		var field := MeshInstance3D.new()
		var qm := QuadMesh.new()
		qm.size = Vector2(3.7, 2.5)
		field.mesh = qm
		var sm := ShaderMaterial.new()
		sm.shader = shader_holo
		sm.set_shader_parameter("gate_color", col)
		field.material_override = sm
		field.position = Vector3(0.0, 1.3, 0.0)
		field.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(field)

		# Weathered chrome-and-rust metal gate pillars + contact AO
		for px in [-1.9, 1.9]:
			var pillar := MeshInstance3D.new()
			var pm := CylinderMesh.new()
			pm.top_radius = 0.11
			pm.bottom_radius = 0.13
			pm.height = 2.75
			pillar.mesh = pm
			pillar.material_override = mat_gate_metal
			pillar.position = Vector3(px, 1.37, 0.0)
			root.add_child(pillar)

			var p_ao := _make_contact_ao_node(0.75)
			p_ao.position = Vector3(px, 0.018, 0.0)
			root.add_child(p_ao)

		# Small backlit SSS outpost pennant on outer gate pillar
		var pennant := MeshInstance3D.new()
		pennant.mesh = mesh_flag_cloth
		pennant.material_override = mat_flag_outpost if is_good else mat_flag_crimson
		pennant.scale = Vector3(0.55, 0.55, 0.55)
		pennant.position = Vector3(float(side) * 1.9 - 0.38, 2.55, 0.0)
		root.add_child(pennant)

		var lbl := Label3D.new()
		lbl.text = _gate_label(op, val)
		lbl.font_size = 114
		lbl.outline_size = 20
		lbl.position = Vector3(0.0, 1.4, 0.16)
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
		root.position = Vector3(ex, 0.0, ez)
		root.scale = Vector3.ONE * sc

		if enemy_scene:
			var model := enemy_scene.instantiate() as Node3D
			model.scale = Vector3.ONE * 0.34
			root.add_child(model)
			_enhance_model_materials(model, true, true)
			_play_loop_anim(model, "Running")
		else:
			var body := MeshInstance3D.new()
			body.mesh = mesh_capsule_fallback
			body.material_override = mat_fallback_enemy
			body.position = Vector3(0.0, 0.5, 0.0)
			root.add_child(body)

		root.add_child(_make_contact_ao_node(1.05))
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
	root.position = Vector3(bx, 0.0, -54.0)

	var bmat := mat_barrel_metal.duplicate() as ShaderMaterial
	var cyl := MeshInstance3D.new()
	cyl.mesh = mesh_cyl_barrel
	cyl.material_override = bmat
	cyl.position = Vector3(0.0, 0.59, 0.0)
	root.add_child(cyl)

	var ring := MeshInstance3D.new()
	var rm := CylinderMesh.new()
	rm.top_radius = 0.51
	rm.bottom_radius = 0.51
	rm.height = 0.16
	ring.mesh = rm
	ring.material_override = mat_barrel_ring
	ring.position = Vector3(0.0, 0.59, 0.0)
	root.add_child(ring)

	root.add_child(_make_contact_ao_node(1.45))

	var hp := 18.0 + wave * 8.0
	var lbl := Label3D.new()
	lbl.text = str(int(ceil(hp)))
	lbl.font_size = 76
	lbl.outline_size = 14
	lbl.position = Vector3(0.0, 1.52, 0.1)
	root.add_child(lbl)

	world_root.add_child(root)
	barrels.append({
		"node": root, "lbl": lbl, "mat": bmat, "flash": 0.0, "x": bx, "z": -54.0, "hp": hp,
		"op": GateOp.ADD_SQUAD if randi() % 2 == 0 else GateOp.DAMAGE,
		"val": randi_range(3, 6), "alive": true
	})

func _spawn_dust_puff(pos: Vector3, is_water: bool) -> void:
	if dust_puffs.size() > 38:
		return
	var m := MeshInstance3D.new()
	m.mesh = mesh_dust_quad
	var dmat := ShaderMaterial.new()
	dmat.shader = shader_dust
	dmat.set_shader_parameter("seed", randf_range(0.0, 40.0))
	if is_water:
		dmat.set_shader_parameter("dust_color", Vector3(0.92, 0.90, 0.86))
		dmat.set_shader_parameter("opacity", 0.50)
	else:
		dmat.set_shader_parameter("dust_color", Vector3(0.84, 0.60, 0.36))
		dmat.set_shader_parameter("opacity", 0.58)
	m.material_override = dmat
	m.position = pos
	var s := randf_range(0.75, 1.35)
	m.scale = Vector3(s, s, s)
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	world_root.add_child(m)
	dust_puffs.append({
		"node": m, "mat": dmat,
		"vel": Vector3(randf_range(-0.9, 0.9), randf_range(0.8, 1.9), TRACK_SPEED * 0.48),
		"life": 0.72, "max_life": 0.72, "base_op": 0.55
	})

func _spawn_fire_explosion(pos: Vector3, col: Color, count: int) -> void:
	# Incandescent bloom fire plumes + glowing ember sparks
	for i in range(maxi(2, count / 4)):
		var f := MeshInstance3D.new()
		f.mesh = mesh_fire_quad
		f.material_override = mat_fire_plume
		f.position = pos + Vector3(randf_range(-0.5, 0.5), randf_range(0.1, 0.6), randf_range(-0.4, 0.4))
		var fs := randf_range(0.9, 1.8)
		f.scale = Vector3(fs, fs, fs)
		f.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		world_root.add_child(f)
		particles.append({
			"node": f, "is_fire": true,
			"vel": Vector3(randf_range(-2.2, 2.2), randf_range(1.6, 4.2), randf_range(-2.0, 2.0)),
			"life": randf_range(0.24, 0.42)
		})

	var emat := _make_emissive(col, 4.0)
	for i in range(count):
		var m := MeshInstance3D.new()
		m.mesh = mesh_bullet
		m.material_override = emat
		m.position = pos
		m.scale = Vector3(0.75, 0.45, 0.75)
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		world_root.add_child(m)
		particles.append({
			"node": m, "is_fire": false,
			"vel": Vector3(randf_range(-4.2, 4.2), randf_range(2.6, 6.8), randf_range(-4.2, 4.2)),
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
	squad_count = maxi(0, squad_count)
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
		m.material_override = mat_bullet_glow
		m.rotation_degrees.x = 90.0
		m.position = Vector3(player_x + off.x, 0.72, off.y - 0.55)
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
	muzzle_flash = maxf(0.0, muzzle_flash - dt * 13.0)

	# Update fire & spark particles
	for i in range(particles.size() - 1, -1, -1):
		var p: Dictionary = particles[i]
		p["life"] = float(p["life"]) - dt
		if float(p["life"]) <= 0.0:
			p["node"].queue_free()
			particles.remove_at(i)
		else:
			var vel: Vector3 = p["vel"]
			if bool(p["is_fire"]):
				vel.y += 1.5 * dt
				p["node"].scale += Vector3.ONE * dt * 1.6
			else:
				vel.y -= 15.0 * dt
			p["vel"] = vel
			p["node"].position += vel * dt

	# Update billowing procedural dust clouds
	for i in range(dust_puffs.size() - 1, -1, -1):
		var d: Dictionary = dust_puffs[i]
		d["life"] = float(d["life"]) - dt
		if float(d["life"]) <= 0.0:
			d["node"].queue_free()
			dust_puffs.remove_at(i)
		else:
			var ratio: float = float(d["life"]) / float(d["max_life"])
			d["node"].position += d["vel"] * dt
			d["node"].scale += Vector3.ONE * dt * 1.45
			var dm: ShaderMaterial = d["mat"]
			dm.set_shader_parameter("opacity", float(d["base_op"]) * ratio)

	if game_over:
		muzzle_light.light_energy = 0.0
		for pl in muzzle_plumes:
			pl.visible = false
		return

	player_x = lerpf(player_x, target_x, minf(1.0, dt * 16.0))
	distance += TRACK_SPEED * dt

	# Scroll flooded water flat (periodic shallow desert oasis every ~88m)
	water_flat_node.position.z += TRACK_SPEED * dt
	if water_flat_node.position.z > 28.0:
		water_flat_node.position.z = -72.0
	water_flat_mat.set_shader_parameter("scroll_dist", distance)

	var wz := water_flat_node.position.z
	var in_water := wz > -16.5 and wz < 16.5
	var water_visible := wz > -78.0 and wz < 22.0

	# Update desert ground procedural scroll + wetness near the flooded flat
	var gmat := desert_ground.mesh.material as ShaderMaterial
	if gmat:
		gmat.set_shader_parameter("scroll_dist", distance)
		var wet_val := clampf(1.0 - absf(wz) / 22.0, 0.0, 1.0)
		gmat.set_shader_parameter("wetness", wet_val)

	# Scroll canyon rock cliffs & boulders
	for chunk in canyon_chunks:
		chunk.position.z += TRACK_SPEED * dt
		if chunk.position.z > 18.0:
			chunk.position.z -= 154.0

	# Camera follow + shake
	var sx := sin(elapsed * 55.0) * screen_shake * 0.22
	var sy := cos(elapsed * 47.0) * screen_shake * 0.16
	var cam_pos := Vector3(player_x * 0.36 + sx, 7.2 + sy, 9.2)
	var cam_tgt := Vector3(player_x * 0.20, 1.0, -12.0)
	camera.position = cam_pos
	camera.look_at(cam_tgt, Vector3.UP)

	# Keep volumetric sunbeams anchored on the horizon
	god_rays_node.position = Vector3(player_x * 0.2 + 22.0, 24.0, -118.0)

	# Sync Planar Reflection camera ONLY when the flooded water flat is visible!
	if water_visible:
		refl_viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		refl_camera.position = Vector3(cam_pos.x, WATER_Y * 2.0 - cam_pos.y, cam_pos.z)
		refl_camera.look_at(Vector3(cam_tgt.x, WATER_Y * 2.0 - cam_tgt.y, cam_tgt.z), Vector3.UP)
	else:
		refl_viewport.render_target_update_mode = SubViewport.UPDATE_DISABLED

	# Position uncapped squad soldiers + tattered crimson battle flag
	for i in range(squad_nodes.size()):
		var off := _squad_offset(i)
		squad_nodes[i].position = Vector3(player_x + off.x, 0.0, off.y)
	squad_flag_root.position = Vector3(player_x - 0.55, 0.0, 0.35)
	squad_flag_root.visible = squad_count > 0

	# Emit soft billowing sand dust (or bright water spray in flooded flat) behind squad feet
	dust_timer -= dt
	if dust_timer <= 0.0 and squad_count > 0:
		var spread := minf(2.6, 0.45 + sqrt(float(squad_count)) * 0.30)
		_spawn_dust_puff(Vector3(player_x + randf_range(-spread, spread), 0.32, randf_range(0.1, 1.2)), in_water)
		dust_timer = 0.065

	# Incandescent muzzle bloom plumes & warm gunfire glow light
	muzzle_light.position = Vector3(player_x, 1.35, -0.8)
	muzzle_light.light_energy = muzzle_flash * 2.8
	for i in range(muzzle_plumes.size()):
		var pl := muzzle_plumes[i]
		if muzzle_flash > 0.18 and i < squad_count:
			var off := _squad_offset(i)
			pl.visible = true
			pl.position = Vector3(player_x + off.x, 0.78, off.y - 0.65)
			var ps := 0.55 + muzzle_flash * 0.55
			pl.scale = Vector3(ps, ps, ps)
		else:
			pl.visible = false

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
		var b: Dictionary = bullets[i]
		b["z"] = float(b["z"]) - 38.0 * dt
		b["node"].position.z = float(b["z"])
		if float(b["z"]) < -68.0 or not bool(b["alive"]):
			b["node"].queue_free()
			bullets.remove_at(i)

	# Gates
	for i in range(gates.size() - 1, -1, -1):
		var g: Dictionary = gates[i]
		g["z"] = float(g["z"]) + TRACK_SPEED * dt
		g["node"].position.z = float(g["z"])
		if not bool(g["triggered"]) and float(g["z"]) >= -0.4 and float(g["z"]) <= 0.9 and absf(player_x - float(g["x"])) <= 1.95:
			var pid: int = g["pair_id"]
			for other in gates:
				if int(other["pair_id"]) == pid:
					other["triggered"] = true
					other["node"].visible = false
			_apply_gate(g["op"], int(g["val"]))
			var col := Color(0.2, 0.85, 1.0) if bool(g["is_good"]) else Color(1.0, 0.25, 0.15)
			_spawn_fire_explosion(Vector3(player_x, 1.0, 0.0), col, 12)
			screen_shake = maxf(screen_shake, 0.25 if bool(g["is_good"]) else 0.45)
		if float(g["z"]) > 6.0:
			g["node"].queue_free()
			gates.remove_at(i)

	# Barrels
	for i in range(barrels.size() - 1, -1, -1):
		var br: Dictionary = barrels[i]
		br["z"] = float(br["z"]) + TRACK_SPEED * dt
		br["node"].position.z = float(br["z"])
		br["flash"] = maxf(0.0, float(br["flash"]) - dt * 7.0)
		var bmat: ShaderMaterial = br["mat"]
		bmat.set_shader_parameter("hit_flash", float(br["flash"]))

		for b in bullets:
			if not bool(b["alive"]): continue
			if Vector2(float(b["x"]) - float(br["x"]), float(b["z"]) - float(br["z"])).length_squared() <= 0.88:
				b["alive"] = false
				br["hp"] = float(br["hp"]) - float(b["dmg"])
				br["flash"] = 1.0
				br["lbl"].text = str(maxi(0, int(ceil(float(br["hp"])))))
				if float(br["hp"]) <= 0.0:
					br["alive"] = false
					score += 25
					_apply_gate(br["op"], int(br["val"]))
					_spawn_fire_explosion(Vector3(float(br["x"]), 0.85, float(br["z"])), Color(1.0, 0.65, 0.12), 18)
					screen_shake = maxf(screen_shake, 0.42)
					break
		if not bool(br["alive"]) or float(br["z"]) > 5.0:
			br["node"].queue_free()
			barrels.remove_at(i)

	# Enemies
	for i in range(enemies.size() - 1, -1, -1):
		var e: Dictionary = enemies[i]
		e["z"] = float(e["z"]) + (TRACK_SPEED + float(e["speed"])) * dt
		if float(e["z"]) > -16.0:
			e["x"] = float(e["x"]) + clampf(player_x - float(e["x"]), -2.5, 2.5) * dt
		e["node"].position = Vector3(float(e["x"]), 0.0, float(e["z"]))

		for b in bullets:
			if not bool(b["alive"]): continue
			var hr: float = float(e["radius"]) + 0.25
			if Vector2(float(b["x"]) - float(e["x"]), float(b["z"]) - float(e["z"])).length_squared() <= hr * hr:
				b["alive"] = false
				e["hp"] = float(e["hp"]) - float(b["dmg"])
				if float(e["hp"]) <= 0.0:
					e["alive"] = false
					score += 150 if bool(e["is_boss"]) else 10
					_update_hud()
					_spawn_fire_explosion(Vector3(float(e["x"]), 0.85, float(e["z"])), Color(1.0, 0.42, 0.10), 24 if bool(e["is_boss"]) else 8)
					if bool(e["is_boss"]): screen_shake = maxf(screen_shake, 0.68)
					break

		if bool(e["alive"]) and float(e["z"]) >= -0.8 and float(e["z"]) <= 1.2:
			var sr := 0.65 + minf(1.3, sqrt(float(squad_count)) * 0.22)
			if absf(float(e["x"]) - player_x) <= sr + float(e["radius"]):
				e["alive"] = false
				var loss := maxi(5, squad_count / 2) if bool(e["is_boss"]) else 1
				squad_count = maxi(0, squad_count - loss)
				_spawn_fire_explosion(Vector3(float(e["x"]), 0.75, 0.0), Color(1.0, 0.35, 0.12), 10)
				screen_shake = maxf(screen_shake, 0.75 if bool(e["is_boss"]) else 0.32)
				if squad_count <= 0:
					game_over = true
					game_over_panel.visible = true
				_sync_squad_visuals()
				_update_hud()

		if not bool(e["alive"]) or float(e["z"]) > 5.0:
			e["node"].queue_free()
			enemies.remove_at(i)
