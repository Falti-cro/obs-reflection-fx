#include <obs-module.h>

#include <algorithm>
#include <cmath>

#define SETTING_POSITION "reflection_position"
#define SETTING_OPACITY "reflection_opacity"
#define SETTING_LENGTH "reflection_length"
#define SETTING_FADE_CURVE "fade_curve"

struct fade_reflex_filter_data {
	obs_source_t *context = nullptr;
	gs_effect_t *effect = nullptr;

	gs_eparam_t *image = nullptr;
	gs_eparam_t *position = nullptr;
	gs_eparam_t *opacity = nullptr;
	gs_eparam_t *length = nullptr;
	gs_eparam_t *fade_curve = nullptr;
	gs_eparam_t *source_height_ratio = nullptr;
	bool params_valid = false;

	float reflection_position = 0.68f;
	float reflection_opacity = 0.45f;
	float reflection_length = 0.50f;
	float reflection_fade_curve = 1.0f;
};

static inline float clamp_float(double value, float minimum, float maximum)
{
	return static_cast<float>(std::clamp(value, static_cast<double>(minimum),
					     static_cast<double>(maximum)));
}

static const char *fade_reflex_filter_name(void *)
{
	return obs_module_text("ImageReflectionFilter");
}

static void fade_reflex_filter_update(void *data, obs_data_t *settings)
{
	auto *filter = static_cast<fade_reflex_filter_data *>(data);

	filter->reflection_position = clamp_float(
		obs_data_get_double(settings, SETTING_POSITION), 0.0f, 1.2f);
	filter->reflection_opacity = clamp_float(
		obs_data_get_double(settings, SETTING_OPACITY), 0.0f, 1.0f);
	filter->reflection_length = clamp_float(
		obs_data_get_double(settings, SETTING_LENGTH), 0.01f, 1.0f);
	filter->reflection_fade_curve = clamp_float(
		obs_data_get_double(settings, SETTING_FADE_CURVE), 0.1f, 4.0f);
}

static void *fade_reflex_filter_create(obs_data_t *settings, obs_source_t *source)
{
	auto *filter = new fade_reflex_filter_data();
	filter->context = source;

	char *effect_path = obs_module_file("effects/image-reflection.effect");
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
	filter->position = gs_effect_get_param_by_name(filter->effect, "reflection_position");
	filter->opacity = gs_effect_get_param_by_name(filter->effect, "reflection_opacity");
	filter->length = gs_effect_get_param_by_name(filter->effect, "reflection_length");
	filter->fade_curve = gs_effect_get_param_by_name(filter->effect, "fade_curve");
	filter->source_height_ratio = gs_effect_get_param_by_name(filter->effect, "source_height_ratio");
	filter->params_valid = filter->image && filter->position && filter->opacity &&
		filter->length && filter->fade_curve && filter->source_height_ratio;

	if (!filter->params_valid) {
		obs_enter_graphics();
		gs_effect_destroy(filter->effect);
		obs_leave_graphics();
		delete filter;
		return nullptr;
	}

	fade_reflex_filter_update(filter, settings);
	return filter;
}

static void fade_reflex_filter_destroy(void *data)
{
	auto *filter = static_cast<fade_reflex_filter_data *>(data);
	if (!filter)
		return;

	obs_enter_graphics();
	if (filter->effect)
		gs_effect_destroy(filter->effect);
	obs_leave_graphics();

	delete filter;
}

static void fade_reflex_filter_render(void *data, gs_effect_t *)
{
	auto *filter = static_cast<fade_reflex_filter_data *>(data);

	if (!filter->effect || !filter->params_valid) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	obs_source_t *target = obs_filter_get_target(filter->context);
	if (!target) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t width = obs_source_get_width(target);
	const uint32_t height = obs_source_get_height(target);
	if (!width || !height) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	if (!obs_source_process_filter_begin(filter->context, GS_RGBA,
					     OBS_NO_DIRECT_RENDERING))
		return;

	gs_effect_set_float(filter->position, filter->reflection_position);
	gs_effect_set_float(filter->opacity, filter->reflection_opacity);
	gs_effect_set_float(filter->length, filter->reflection_length);
	gs_effect_set_float(filter->fade_curve, filter->reflection_fade_curve);
	const uint32_t source_height = obs_source_get_base_height(target);
	const uint32_t output_height = source_height + static_cast<uint32_t>(
		std::ceil(static_cast<double>(source_height) * filter->reflection_length));
	if (!source_height || !output_height) {
		obs_source_skip_video_filter(filter->context);
		return;
	}

	gs_effect_set_float(filter->source_height_ratio,
		static_cast<float>(source_height) / static_cast<float>(output_height));

	obs_source_process_filter_end(filter->context, filter->effect, width, output_height);
}

static obs_properties_t *fade_reflex_filter_properties(void *)
{
	obs_properties_t *properties = obs_properties_create();
	if (!properties)
		return nullptr;

	obs_properties_add_float_slider(properties, SETTING_POSITION,
		obs_module_text("MirrorPosition"), 0.0, 1.2, 0.001);
	obs_properties_add_float_slider(properties, SETTING_OPACITY,
		obs_module_text("ReflectionOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_LENGTH,
		obs_module_text("ReflectionLength"), 0.01, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_FADE_CURVE,
		obs_module_text("FadeCurve"), 0.1, 4.0, 0.05);

	return properties;
}

static obs_properties_t *fade_reflex_filter_properties2(void *data, void *)
{
	return fade_reflex_filter_properties(data);
}

static uint32_t fade_reflex_filter_width(void *data)
{
	auto *filter = static_cast<fade_reflex_filter_data *>(data);
	obs_source_t *target = obs_filter_get_target(filter->context);
	return target ? obs_source_get_base_width(target) : 0;
}

static uint32_t fade_reflex_filter_height(void *data)
{
	auto *filter = static_cast<fade_reflex_filter_data *>(data);
	obs_source_t *target = obs_filter_get_target(filter->context);
	if (!target)
		return 0;

	const uint32_t source_height = obs_source_get_base_height(target);
	return source_height + static_cast<uint32_t>(
		std::ceil(static_cast<double>(source_height) * filter->reflection_length));
}

static void fade_reflex_filter_defaults(obs_data_t *settings)
{
	obs_data_set_default_double(settings, SETTING_POSITION, 0.68);
	obs_data_set_default_double(settings, SETTING_OPACITY, 0.45);
	obs_data_set_default_double(settings, SETTING_LENGTH, 0.50);
	obs_data_set_default_double(settings, SETTING_FADE_CURVE, 1.0);
}

struct obs_source_info fade_reflex_filter_info = [] {
	obs_source_info info{};
	info.id = "fade_reflex";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = fade_reflex_filter_name;
	info.create = fade_reflex_filter_create;
	info.destroy = fade_reflex_filter_destroy;
	info.update = fade_reflex_filter_update;
	info.get_defaults = fade_reflex_filter_defaults;
	info.get_properties = fade_reflex_filter_properties;
	info.get_properties2 = fade_reflex_filter_properties2;
	info.video_render = fade_reflex_filter_render;
	info.get_width = fade_reflex_filter_width;
	info.get_height = fade_reflex_filter_height;
	return info;
}();
