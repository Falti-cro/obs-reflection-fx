#include <obs-module.h>

#include <algorithm>
#include <cmath>
#include <cinttypes>

#define SETTING_TYPE "reflection_type"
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
	gs_eparam_t *opacity = nullptr;
	gs_eparam_t *length = nullptr;
	gs_eparam_t *fade_curve = nullptr;
	gs_eparam_t *perspective = nullptr;
	gs_eparam_t *source_height_ratio = nullptr;
	bool params_valid = false;
	uint64_t render_count = 0;

	int reflection_mode = static_cast<int>(reflection_type::Simple);
	float reflection_opacity = 0.45f;
	float reflection_length = 0.50f;
	float reflection_fade_curve = 1.0f;
	float surface_perspective = 0.35f;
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
	filter->reflection_mode = static_cast<int>(
		std::clamp<int64_t>(obs_data_get_int(settings, SETTING_TYPE), 0, 1));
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
	char *effect_path = obs_module_file("effects/reflection.effect");
	char *error_string = nullptr;

	obs_enter_graphics();
	filter->effect = gs_effect_create_from_file(effect_path, &error_string);
	obs_leave_graphics();

	bfree(effect_path);

	if (!filter->effect) {
		bfree(error_string);
		delete filter;
		return nullptr;
	}

	bfree(error_string);

	filter->image = gs_effect_get_param_by_name(filter->effect, "image");
	filter->type = gs_effect_get_param_by_name(filter->effect, "reflection_type");
	filter->opacity = gs_effect_get_param_by_name(filter->effect, "reflection_opacity");
	filter->length = gs_effect_get_param_by_name(filter->effect, "reflection_length");
	filter->fade_curve = gs_effect_get_param_by_name(filter->effect, "fade_curve");
	filter->perspective = gs_effect_get_param_by_name(filter->effect, "surface_perspective");
	filter->source_height_ratio = gs_effect_get_param_by_name(filter->effect, "source_height_ratio");
	filter->params_valid = filter->image && filter->type && filter->opacity &&
		filter->length && filter->fade_curve && filter->perspective &&
		filter->source_height_ratio;

	blog(LOG_INFO, "[Reflection] Effect params: image=%p type=%p opacity=%p length=%p fade=%p perspective=%p height_ratio=%p valid=%d",
	     (void *)filter->image, (void *)filter->type, (void *)filter->opacity,
	     (void *)filter->length, (void *)filter->fade_curve, (void *)filter->perspective,
	     (void *)filter->source_height_ratio, filter->params_valid ? 1 : 0);

	reflection_filter_update(filter, settings);
	return filter;
}

static void reflection_filter_destroy(void *data)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	if (!filter)
		return;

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

	if (!target || !filter->effect || !filter->params_valid) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t width = obs_source_get_base_width(target);
	const uint32_t source_height = obs_source_get_base_height(target);
	if (!width || !source_height) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t output_height = source_height +
		static_cast<uint32_t>(std::ceil(source_height * filter->reflection_length));
	++filter->render_count;
	if (filter->render_count <= 5 || filter->render_count % 300 == 0)
		blog(LOG_INFO, "[Reflection] Render #%" PRIu64 " target='%s' src=%ux%u out=%ux%u mode=%d opacity=%.3f length=%.3f",
		     filter->render_count, obs_source_get_name(target), width, source_height,
		     width, output_height, filter->reflection_mode, filter->reflection_opacity,
		     filter->reflection_length);

	if (!filter->source_texrender) {
		filter->source_texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	}
	if (!filter->output_texrender) {
		filter->output_texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	}
	if (!filter->source_texrender || !filter->output_texrender) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	vec4 clear_color;
	vec4_zero(&clear_color);

	// First capture the source at its native dimensions. No scaling or
	// enlargement is applied to the original image.
	if (!gs_texrender_begin(filter->source_texrender, width, source_height)) {
		blog(LOG_ERROR, "[Reflection] source_texrender_begin failed (%ux%u)", width, source_height);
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
		blog(LOG_ERROR, "[Reflection] output_texrender_begin failed (%ux%u)", width, output_height);
		obs_source_skip_video_filter(filter->context);
		return;
	}
	gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);
	gs_ortho(0.0f, static_cast<float>(width), 0.0f,
		 static_cast<float>(output_height), -100.0f, 100.0f);

	gs_effect_set_int(filter->type, filter->reflection_mode);
	gs_effect_set_float(filter->opacity, filter->reflection_opacity);
	gs_effect_set_float(filter->length, filter->reflection_length);
	gs_effect_set_float(filter->fade_curve, filter->reflection_fade_curve);
	gs_effect_set_float(filter->perspective, filter->surface_perspective);
	gs_effect_set_float(filter->source_height_ratio,
		static_cast<float>(source_height) / static_cast<float>(output_height));

	// Bind the captured source explicitly to the shader's image parameter.
	gs_effect_set_texture(filter->image,
			      gs_texrender_get_texture(filter->source_texrender));

	bool drew = false;
	while (gs_effect_loop(filter->effect, "Draw")) {
		drew = true;
		gs_draw_sprite(gs_texrender_get_texture(filter->source_texrender),
			       0, width, output_height);
	}
	if (!drew)
		blog(LOG_ERROR, "[Reflection] Technique 'Draw' produced no pass");
	gs_texrender_end(filter->output_texrender);

	// Bind the completed composite for the output pass.
	gs_effect_set_texture(filter->image,
			      gs_texrender_get_texture(filter->output_texrender));

	// Present the enlarged result to OBS at its expanded dimensions.
	drew = false;
	while (gs_effect_loop(filter->effect, "DrawOutput")) {
		drew = true;
		gs_draw_sprite(gs_texrender_get_texture(filter->output_texrender),
			       0, width, output_height);
	}
	if (!drew)
		blog(LOG_ERROR, "[Reflection] Technique 'DrawOutput' produced no pass");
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
