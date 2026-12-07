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

	gs_eparam_t *image = nullptr;
	gs_eparam_t *type = nullptr;
	gs_eparam_t *position = nullptr;
	gs_eparam_t *opacity = nullptr;
	gs_eparam_t *length = nullptr;
	gs_eparam_t *fade_curve = nullptr;
	gs_eparam_t *perspective = nullptr;
	gs_eparam_t *source_height_ratio = nullptr;
	bool params_valid = false;

	int reflection_mode = static_cast<int>(reflection_type::Simple);
	float reflection_position = 0.68f;
	float reflection_opacity = 0.45f;
	// Normalized fraction of the image area available below the mirror line.
	float reflection_length = 0.50f;
	float reflection_fade_curve = 1.0f;
	float surface_perspective = 0.35f;

	uint64_t render_count = 0;
	uint64_t skipped_render_count = 0;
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

	blog(LOG_INFO,
	     "[Reflection] Settings updated: source='%s', mode=%d, position=%.3f, "
	     "opacity=%.3f, length=%.3f, "
	     "fade_curve=%.3f, perspective=%.3f",
	     filter->context ? obs_source_get_name(filter->context) : "(null)",
	     filter->reflection_mode, filter->reflection_position,
	     filter->reflection_opacity, filter->reflection_length,
	     filter->reflection_fade_curve, filter->surface_perspective);
}

static void *reflection_filter_create(obs_data_t *settings, obs_source_t *source)
{
	auto *filter = new reflection_filter_data();
	filter->context = source;

	blog(LOG_INFO, "[Reflection] Source configurable=%s",
	     obs_source_configurable(source) ? "true" : "false");

	char *effect_path = obs_module_file("effects/reflection.effect");
	char *error_string = nullptr;

	blog(LOG_INFO, "[Reflection] Creating filter instance: source='%s', effect='%s'",
	     source ? obs_source_get_name(source) : "(null)",
	     effect_path ? effect_path : "(null)");

	obs_enter_graphics();
	filter->effect = gs_effect_create_from_file(effect_path, &error_string);
	obs_leave_graphics();

	bfree(effect_path);

	if (!filter->effect) {
		blog(LOG_ERROR, "[Reflection] Could not load reflection.effect: %s",
		     error_string ? error_string : "unknown error");
		bfree(error_string);
		delete filter;
		return nullptr;
	}

	bfree(error_string);

	filter->image = gs_effect_get_param_by_name(filter->effect, "image");
	filter->type = gs_effect_get_param_by_name(filter->effect, "reflection_type");
	filter->position = gs_effect_get_param_by_name(filter->effect, "reflection_position");
	filter->opacity = gs_effect_get_param_by_name(filter->effect, "reflection_opacity");
	filter->length = gs_effect_get_param_by_name(filter->effect, "reflection_length");
	filter->fade_curve = gs_effect_get_param_by_name(filter->effect, "fade_curve");
	filter->perspective = gs_effect_get_param_by_name(filter->effect, "surface_perspective");
	filter->source_height_ratio = gs_effect_get_param_by_name(filter->effect, "source_height_ratio");
	filter->params_valid = filter->image && filter->type && filter->position &&
		filter->opacity && filter->length && filter->fade_curve &&
		filter->perspective && filter->source_height_ratio;

	blog(filter->params_valid ? LOG_INFO : LOG_ERROR,
	     "[Reflection] Effect parameters: image=%s type=%s position=%s opacity=%s "
	     "length=%s fade_curve=%s perspective=%s",
	     filter->image ? "OK" : "MISSING",
	     filter->type ? "OK" : "MISSING",
	     filter->position ? "OK" : "MISSING",
	     filter->opacity ? "OK" : "MISSING",
	     filter->length ? "OK" : "MISSING",
	     filter->fade_curve ? "OK" : "MISSING",
	     filter->perspective ? "OK" : "MISSING");

	if (!filter->params_valid) {
		obs_enter_graphics();
		gs_effect_destroy(filter->effect);
		obs_leave_graphics();
		delete filter;
		return nullptr;
	}

	reflection_filter_update(filter, settings);
	blog(LOG_INFO, "[Reflection] Filter instance ready: source='%s'",
	     obs_source_get_name(source));
	return filter;
}

static void reflection_filter_destroy(void *data)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	if (!filter)
		return;

	blog(LOG_INFO,
	     "[Reflection] Destroying filter: source='%s', rendered_frames=%" PRIu64
	     ", skipped_frames=%" PRIu64,
	     filter->context ? obs_source_get_name(filter->context) : "(null)",
	     filter->render_count, filter->skipped_render_count);

	obs_enter_graphics();
	if (filter->effect)
		gs_effect_destroy(filter->effect);
	obs_leave_graphics();

	delete filter;
}

static void reflection_filter_render(void *data, gs_effect_t *)
{
	auto *filter = static_cast<reflection_filter_data *>(data);
	++filter->render_count;

	if (!filter->effect || !filter->params_valid) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[Reflection] Render skipped: effect or parameters invalid");
		obs_source_skip_video_filter(filter->context);
		return;
	}

	obs_source_t *target = obs_filter_get_target(filter->context);
	if (!target) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[Reflection] Render skipped: filter has no target");
		obs_source_skip_video_filter(filter->context);
		return;
	}

	const uint32_t width = obs_source_get_width(target);
	const uint32_t height = obs_source_get_height(target);
	if (!width || !height) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[Reflection] Render skipped: invalid target dimensions %ux%u",
			     width, height);
		obs_source_skip_video_filter(filter->context);
		return;
	}

	// Pass the slider value directly to the effect, as in the original implementation.

	if (filter->render_count <= 5 || filter->render_count % 300 == 0) {
		blog(LOG_INFO,
		     "[Reflection] Render #%" PRIu64 ": source='%s', size=%ux%u, mode=%d, "
		     "position=%.3f, length=%.3f, opacity=%.3f, "
		     "fade_curve=%.3f, perspective=%.3f",
		     filter->render_count, obs_source_get_name(target), width, height,
		     filter->reflection_mode, filter->reflection_position,
		     filter->reflection_length,
		     filter->reflection_opacity, filter->reflection_fade_curve,
		     filter->surface_perspective);
	}

	// Keep the original OBS filter pipeline: reflection is composited directly
	// into the source image at its native dimensions.
	if (!obs_source_process_filter_begin(filter->context, GS_RGBA,
					     OBS_NO_DIRECT_RENDERING)) {
		++filter->skipped_render_count;
		if (filter->skipped_render_count <= 5)
			blog(LOG_WARNING, "[Reflection] obs_source_process_filter_begin failed");
		return;
	}

	gs_effect_set_int(filter->type, filter->reflection_mode);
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

	gs_effect_set_float(filter->perspective, filter->surface_perspective);
	gs_effect_set_float(filter->source_height_ratio,
		static_cast<float>(source_height) / static_cast<float>(output_height));

	obs_source_process_filter_end(filter->context, filter->effect, width, output_height);
}

static obs_properties_t *reflection_filter_properties(void *data)
{
	obs_properties_t *properties = obs_properties_create();
	if (!properties) {
		blog(LOG_ERROR, "[Reflection] obs_properties_create returned NULL");
		return nullptr;
	}

	obs_property_t *type = obs_properties_add_list(
		properties, SETTING_TYPE, obs_module_text("ReflectionType"),
		OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	if (type) {
		obs_property_list_add_int(type, obs_module_text("Simple"), 0);
		obs_property_list_add_int(type, obs_module_text("Surface"), 1);
	}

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

	// Count the actual entries returned to OBS, not merely the calls made above.
	size_t property_count = 0;
	obs_property_t *property = obs_properties_first(properties);
	while (property) {
		++property_count;
		if (!obs_property_next(&property))
			break;
	}

	blog(LOG_INFO,
	     "[Reflection] Properties callback: data=%p, list=%p, entries=%zu",
	     data, static_cast<void *>(properties), property_count);
	return properties;
}

static obs_properties_t *reflection_filter_properties2(void *data, void *)
{
	return reflection_filter_properties(data);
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
		std::ceil(static_cast<double>(source_height) * filter->reflection_length));
}

static void reflection_filter_defaults(obs_data_t *settings)
{
	obs_data_set_default_int(settings, SETTING_TYPE, 0);
	obs_data_set_default_double(settings, SETTING_POSITION, 0.68);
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
	info.get_properties2 = reflection_filter_properties2;
	info.video_render = reflection_filter_render;
	info.get_width = reflection_filter_width;
	info.get_height = reflection_filter_height;
	return info;
}();
