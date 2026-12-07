#include <obs-module.h>

#include <algorithm>
#include <cmath>
#include <cinttypes>

#define SETTING_TYPE "reflection_type"
#define SETTING_POSITION "reflection_position"
#define SETTING_OPACITY "reflection_opacity"
#define SETTING_LENGTH "reflection_length"
#define SETTING_FADE_CURVE "fade_curve"
#define SETTING_PERSPECTIVE "surface_perspective"

enum class reflection_type : int {
	Simple = 0,
	Surface = 1,
};

struct reflection_filter_data {
	obs_source_t *context = nullptr;
	gs_effect_t *effect = nullptr;
	gs_texrender_t *source_texrender = nullptr;
	gs_texrender_t *output_texrender = nullptr;

	gs_eparam_t *image = nullptr;
	gs_eparam_t *type = nullptr;
	gs_eparam_t *position = nullptr;
	gs_eparam_t *opacity = nullptr;
	gs_eparam_t *length = nullptr;
	gs_eparam_t *fade_curve = nullptr;
	gs_eparam_t *perspective = nullptr;
	gs_eparam_t *source_height_ratio = nullptr;

	int reflection_mode = static_cast<int>(reflection_type::Simple);
	float reflection_position = 1.0f;
	float reflection_opacity = 0.45f;
	float reflection_length = 0.50f;
	float reflection_fade_curve = 1.0f;
	float surface_perspective = 0.35f;
	uint64_t render_count = 0;
};

static inline float clamp_float(double value, float minimum, float maximum)
{
	return static_cast<float>(std::clamp(value, static_cast<double>(minimum),
					     static_cast<double>(maximum)));
}

static const char *reflection_filter_name(void *)
{
	return obs_module_text("ReflectionFilter");
}

static void reflection_filter_update(void *data, obs_data_t *settings)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	blog(LOG_INFO, "[Reflection] Settings update: source='%s', type=%" PRId64 ", mirror_position=%.4f, opacity=%.4f, length=%.4f, fade_curve=%.4f, perspective=%.4f",
	     filter->context ? obs_source_get_name(filter->context) : "(null)",
	     obs_data_get_int(settings, SETTING_TYPE), obs_data_get_double(settings, SETTING_POSITION),
	     obs_data_get_double(settings, SETTING_OPACITY), obs_data_get_double(settings, SETTING_LENGTH),
	     obs_data_get_double(settings, SETTING_FADE_CURVE), obs_data_get_double(settings, SETTING_PERSPECTIVE));

	filter->reflection_mode = static_cast<int>(
		std::clamp<int64_t>(obs_data_get_int(settings, SETTING_TYPE), 0, 1));
	filter->reflection_position = clamp_float(
		obs_data_get_double(settings, SETTING_POSITION), 0.0f, 1.0f);
	filter->reflection_opacity = clamp_float(
		obs_data_get_double(settings, SETTING_OPACITY), 0.0f, 1.0f);
	filter->reflection_length = clamp_float(
		obs_data_get_double(settings, SETTING_LENGTH), 0.01f, 1.0f);
	filter->reflection_fade_curve = clamp_float(
		obs_data_get_double(settings, SETTING_FADE_CURVE), 0.1f, 4.0f);
	filter->surface_perspective = clamp_float(
		obs_data_get_double(settings, SETTING_PERSPECTIVE), 0.0f, 2.0f);
}

static void *reflection_filter_create(obs_data_t *settings, obs_source_t *source)
{
	auto *filter = new reflection_filter_data();
	filter->context = source;
	blog(LOG_INFO, "[Reflection] Creating filter instance: source='%s', context=%p", obs_source_get_name(source), (void *)source);

	char *effect_path = obs_module_file("effects/reflection.effect");
	char *error_string = nullptr;

	blog(LOG_INFO, "[Reflection] Loading effect: path='%s'", effect_path ? effect_path : "(null)");
	obs_enter_graphics();
	filter->effect = gs_effect_create_from_file(effect_path, &error_string);
	obs_leave_graphics();

	bfree(effect_path);

	if (!filter->effect) {
		blog(LOG_ERROR, "[Reflection] ERROR: Could not load reflection.effect: %s",
		     error_string ? error_string : "unknown error");
		bfree(error_string);
		delete filter;
		return nullptr;
	}

	blog(LOG_INFO, "[Reflection] Effect loaded successfully.");
	bfree(error_string);

	filter->image = gs_effect_get_param_by_name(filter->effect, "image");
	filter->type = gs_effect_get_param_by_name(filter->effect, "reflection_type");
	filter->position = gs_effect_get_param_by_name(filter->effect, "reflection_position");
	filter->opacity = gs_effect_get_param_by_name(filter->effect, "reflection_opacity");
	filter->length = gs_effect_get_param_by_name(filter->effect, "reflection_length");
	filter->fade_curve = gs_effect_get_param_by_name(filter->effect, "fade_curve");
	filter->perspective = gs_effect_get_param_by_name(filter->effect, "surface_perspective");
	filter->source_height_ratio = gs_effect_get_param_by_name(filter->effect, "source_height_ratio");
	blog(LOG_INFO, "[Reflection] Effect parameters: image=%s type=%s position=%s opacity=%s length=%s fade_curve=%s perspective=%s source_height_ratio=%s",
	     filter->image ? "OK" : "MISSING", filter->type ? "OK" : "MISSING", filter->position ? "OK" : "MISSING",
	     filter->opacity ? "OK" : "MISSING", filter->length ? "OK" : "MISSING", filter->fade_curve ? "OK" : "MISSING",
	     filter->perspective ? "OK" : "MISSING", filter->source_height_ratio ? "OK" : "MISSING");

	reflection_filter_update(filter, settings);
	return filter;
}

static void reflection_filter_destroy(void *data)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	if (!filter)
		return;
	blog(LOG_INFO, "[Reflection] Destroying filter instance: source='%s', rendered_frames=%" PRIu64,
	     filter->context ? obs_source_get_name(filter->context) : "(null)", filter->render_count);

	obs_enter_graphics();
	if (filter->source_texrender)
		gs_texrender_destroy(filter->source_texrender);
	if (filter->output_texrender)
		gs_texrender_destroy(filter->output_texrender);
	if (filter->effect)
		gs_effect_destroy(filter->effect);
	obs_leave_graphics();

	delete filter;
}

static void reflection_filter_render(void *data, gs_effect_t *)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	obs_source_t *target = obs_filter_get_target(filter->context);

	if (!target || !filter->effect) {
		if (filter->render_count < 3) blog(LOG_WARNING, "[Reflection] Render skipped: target=%s effect=%s", target ? "valid" : "NULL", filter->effect ? "valid" : "NULL");
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t width = obs_source_get_base_width(target);
	const uint32_t source_height = obs_source_get_base_height(target);
	if (!width || !source_height) {
		if (filter->render_count < 3) blog(LOG_WARNING, "[Reflection] Render skipped: invalid source dimensions %ux%u", width, source_height);
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t output_height = source_height +
		static_cast<uint32_t>(std::ceil(source_height * filter->reflection_length));
	++filter->render_count;
	if (filter->render_count <= 5 || filter->render_count % 300 == 0)
		blog(LOG_INFO, "[Reflection] Render #%" PRIu64 ": source='%s' source=%ux%u output=%ux%u mode=%d mirror_position=%.4f opacity=%.4f length=%.4f fade_curve=%.4f perspective=%.4f source_ratio=%.6f",
		     filter->render_count, obs_source_get_name(target), width, source_height, width, output_height,
		     filter->reflection_mode, filter->reflection_position, filter->reflection_opacity, filter->reflection_length,
		     filter->reflection_fade_curve, filter->surface_perspective,
		     static_cast<float>(source_height) / static_cast<float>(output_height));

	if (!filter->source_texrender) {
		filter->source_texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
		blog(filter->source_texrender ? LOG_INFO : LOG_ERROR, "[Reflection] Source texrender creation: %s", filter->source_texrender ? "OK" : "FAILED");
	}
	if (!filter->output_texrender) {
		filter->output_texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
		blog(filter->output_texrender ? LOG_INFO : LOG_ERROR, "[Reflection] Output texrender creation: %s", filter->output_texrender ? "OK" : "FAILED");
	}
	if (!filter->source_texrender || !filter->output_texrender) {
		blog(LOG_ERROR, "[Reflection] Cannot render: texrender allocation failed.");
		obs_source_skip_video_filter(filter->context);
		return;
	}

	vec4 clear_color;
	vec4_zero(&clear_color);

	// First capture the source at its native dimensions. No scaling or
	// enlargement is applied to the original image.
	if (!gs_texrender_begin(filter->source_texrender, width, source_height)) {
		blog(LOG_ERROR, "[Reflection] Source texrender begin failed: %ux%u", width, source_height);
		obs_source_skip_video_filter(filter->context);
		return;
	}
	gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);
	gs_ortho(0.0f, static_cast<float>(width), 0.0f,
		 static_cast<float>(source_height), -100.0f, 100.0f);
	obs_source_video_render(target);
	gs_texrender_end(filter->source_texrender);

	// Render the composite into a genuinely larger transparent texture.
	if (!gs_texrender_begin(filter->output_texrender, width, output_height)) {
		blog(LOG_ERROR, "[Reflection] Output texrender begin failed: %ux%u", width, output_height);
		obs_source_skip_video_filter(filter->context);
		return;
	}
	gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);
	gs_ortho(0.0f, static_cast<float>(width), 0.0f,
		 static_cast<float>(output_height), -100.0f, 100.0f);

	gs_effect_set_texture(filter->image,
		gs_texrender_get_texture(filter->source_texrender));
	gs_effect_set_int(filter->type, filter->reflection_mode);
	gs_effect_set_float(filter->position, filter->reflection_position);
	gs_effect_set_float(filter->opacity, filter->reflection_opacity);
	gs_effect_set_float(filter->length, filter->reflection_length);
	gs_effect_set_float(filter->fade_curve, filter->reflection_fade_curve);
	gs_effect_set_float(filter->perspective, filter->surface_perspective);
	gs_effect_set_float(filter->source_height_ratio,
		static_cast<float>(source_height) / static_cast<float>(output_height));

	while (gs_effect_loop(filter->effect, "Draw"))
		gs_draw_sprite(gs_texrender_get_texture(filter->source_texrender),
			       0, width, output_height);
	gs_texrender_end(filter->output_texrender);

	// Present the enlarged result to OBS at its expanded dimensions.
	gs_effect_set_texture(filter->image,
		gs_texrender_get_texture(filter->output_texrender));
	while (gs_effect_loop(filter->effect, "DrawOutput"))
		gs_draw_sprite(gs_texrender_get_texture(filter->output_texrender),
			       0, width, output_height);
}

static uint32_t reflection_filter_width(void *data)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	obs_source_t *target = obs_filter_get_target(filter->context);
	return target ? obs_source_get_base_width(target) : 0;
}

static uint32_t reflection_filter_height(void *data)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	obs_source_t *target = obs_filter_get_target(filter->context);
	if (!target)
		return 0;

	const uint32_t source_height = obs_source_get_base_height(target);
	return source_height + static_cast<uint32_t>(
		std::ceil(source_height * filter->reflection_length));
}

static obs_properties_t *reflection_filter_properties(void *)
{
	obs_properties_t *properties = obs_properties_create();

	obs_property_t *type = obs_properties_add_list(
		properties, SETTING_TYPE, obs_module_text("ReflectionType"),
		OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(type, obs_module_text("Simple"), 0);
	obs_property_list_add_int(type, obs_module_text("Surface"), 1);

	obs_properties_add_float_slider(properties, SETTING_POSITION,
		obs_module_text("ReflectionPosition"), 0.0, 1.0, 0.005);
	obs_properties_add_float_slider(properties, SETTING_OPACITY,
		obs_module_text("ReflectionOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_LENGTH,
		obs_module_text("ReflectionLength"), 0.01, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_FADE_CURVE,
		obs_module_text("FadeCurve"), 0.1, 4.0, 0.05);
	obs_properties_add_float_slider(properties, SETTING_PERSPECTIVE,
		obs_module_text("SurfacePerspective"), 0.0, 2.0, 0.05);

	return properties;
}

static void reflection_filter_defaults(obs_data_t *settings)
{
	obs_data_set_default_int(settings, SETTING_TYPE, 0);
	obs_data_set_default_double(settings, SETTING_POSITION, 1.0);
	obs_data_set_default_double(settings, SETTING_OPACITY, 0.45);
	obs_data_set_default_double(settings, SETTING_LENGTH, 0.50);
	obs_data_set_default_double(settings, SETTING_FADE_CURVE, 1.0);
	obs_data_set_default_double(settings, SETTING_PERSPECTIVE, 0.35);
}

struct obs_source_info reflection_filter_info = [] {
	obs_source_info info{};
	info.id = "obs_reflection_filter";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = reflection_filter_name;
	info.create = reflection_filter_create;
	info.destroy = reflection_filter_destroy;
	info.update = reflection_filter_update;
	info.get_defaults = reflection_filter_defaults;
	info.get_properties = reflection_filter_properties;
	info.video_render = reflection_filter_render;
	info.get_width = reflection_filter_width;
	info.get_height = reflection_filter_height;
	return info;
}();
