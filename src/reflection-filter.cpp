#include <obs-module.h>

#include <algorithm>
#include <cmath>
#include <cinttypes>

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

	uint64_t render_count = 0;
	uint64_t skipped_render_count = 0;
};

static inline float clamp_float(double value, float minimum, float maximum)
{
	return static_cast<float>(std::clamp(value, static_cast<double>(minimum),
					     static_cast<double>(maximum)));
}

static const char *fade_reflex_filter_name(void *)
{
	return obs_module_text("FadeReflexFilter");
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

	blog(LOG_INFO,
	     "[FadeReflex] Settings updated: source='%s', position=%.3f, "
	     "opacity=%.3f, length=%.3f, fade_curve=%.3f",
	     filter->context ? obs_source_get_name(filter->context) : "(null)",
	     filter->reflection_position, filter->reflection_opacity,
	     filter->reflection_length, filter->reflection_fade_curve);
}

static void *fade_reflex_filter_create(obs_data_t *settings, obs_source_t *source)
{
	auto *filter = new fade_reflex_filter_data();
	filter->context = source;

	blog(LOG_INFO, "[FadeReflex] Source configurable=%s",
	     obs_source_configurable(source) ? "true" : "false");

	char *effect_path = obs_module_file("effects/fade-reflex.effect");
	char *error_string = nullptr;

	blog(LOG_INFO, "[FadeReflex] Creating filter instance: source='%s', effect='%s'",
	     source ? obs_source_get_name(source) : "(null)",
	     effect_path ? effect_path : "(null)");

	obs_enter_graphics();
	filter->effect = gs_effect_create_from_file(effect_path, &error_string);
	obs_leave_graphics();

	bfree(effect_path);

	if (!filter->effect) {
		blog(LOG_ERROR, "[FadeReflex] Could not load fade-reflex.effect: %s",
		     error_string ? error_string : "unknown error");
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

	blog(filter->params_valid ? LOG_INFO : LOG_ERROR,
	     "[FadeReflex] Effect parameters: image=%s position=%s opacity=%s "
	     "length=%s fade_curve=%s source_height_ratio=%s",
	     filter->image ? "OK" : "MISSING",
	     filter->position ? "OK" : "MISSING",
	     filter->opacity ? "OK" : "MISSING",
	     filter->length ? "OK" : "MISSING",
	     filter->fade_curve ? "OK" : "MISSING",
	     filter->source_height_ratio ? "OK" : "MISSING");

	if (!filter->params_valid) {
		obs_enter_graphics();
		gs_effect_destroy(filter->effect);
		obs_leave_graphics();
		delete filter;
		return nullptr;
	}

	fade_reflex_filter_update(filter, settings);
	blog(LOG_INFO, "[FadeReflex] Filter instance ready: source='%s'",
	     obs_source_get_name(source));
	return filter;
}

static void fade_reflex_filter_destroy(void *data)
{
	auto *filter = static_cast<fade_reflex_filter_data *>(data);
	if (!filter)
		return;

	blog(LOG_INFO,
	     "[FadeReflex] Destroying filter: source='%s', rendered_frames=%" PRIu64
	     ", skipped_frames=%" PRIu64,
	     filter->context ? obs_source_get_name(filter->context) : "(null)",
	     filter->render_count, filter->skipped_render_count);

	obs_enter_graphics();
	if (filter->effect)
		gs_effect_destroy(filter->effect);
	obs_leave_graphics();

	delete filter;
}

static void fade_reflex_filter_render(void *data, gs_effect_t *)
{
	auto *filter = static_cast<fade_reflex_filter_data *>(data);
	++filter->render_count;

	if (!filter->effect || !filter->params_valid) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[FadeReflex] Render skipped: effect or parameters invalid");
		obs_source_skip_video_filter(filter->context);
		return;
	}

	obs_source_t *target = obs_filter_get_target(filter->context);
	if (!target) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[FadeReflex] Render skipped: filter has no target");
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t width = obs_source_get_width(target);
	const uint32_t height = obs_source_get_height(target);
	if (!width || !height) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[FadeReflex] Render skipped: invalid target dimensions %ux%u",
			     width, height);
		obs_source_skip_video_filter(filter->context);
		return;
	}

	if (filter->render_count <= 5 || filter->render_count % 300 == 0) {
		blog(LOG_INFO,
		     "[FadeReflex] Render #%" PRIu64 ": source='%s', size=%ux%u, "
		     "position=%.3f, length=%.3f, opacity=%.3f, fade_curve=%.3f",
		     filter->render_count, obs_source_get_name(target), width, height,
		     filter->reflection_position, filter->reflection_length,
		     filter->reflection_opacity, filter->reflection_fade_curve);
	}

	if (!obs_source_process_filter_begin(filter->context, GS_RGBA,
					     OBS_NO_DIRECT_RENDERING)) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[FadeReflex] obs_source_process_filter_begin failed");
		return;
	}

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
	if (!properties) {
		blog(LOG_ERROR, "[FadeReflex] obs_properties_create returned NULL");
		return nullptr;
	}

	obs_properties_add_float_slider(properties, SETTING_POSITION,
		obs_module_text("MirrorPosition"), 0.0, 1.2, 0.001);
	obs_properties_add_float_slider(properties, SETTING_OPACITY,
		obs_module_text("ReflectionOpacity"), 0.0, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_LENGTH,
		obs_module_text("ReflectionLength"), 0.01, 1.0, 0.01);
	obs_properties_add_float_slider(properties, SETTING_FADE_CURVE,
		obs_module_text("FadeCurve"), 0.1, 4.0, 0.05);

	size_t property_count = 0;
	obs_property_t *property = obs_properties_first(properties);
	while (property) {
		++property_count;
		if (!obs_property_next(&property))
			break;
	}

	blog(LOG_INFO,
	     "[FadeReflex] Properties callback: list=%p, entries=%zu",
	     static_cast<void *>(properties), property_count);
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
