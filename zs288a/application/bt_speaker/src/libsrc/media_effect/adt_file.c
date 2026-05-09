#include <sdfs.h>
#include <media_player.h>

//return <= 0 means NOT matched
/*
int adt_file_match_geq(const char * adt_file_name, const char * flow_name, const char * geq_type_name, void **geq_params_ret)
{
	char *file_base;
	int file_length;
	struct adt_tag_info tmp_adt_tag_info;
	struct adt_geq_header* p_geq_header;

	if (sd_fmap(adt_file_name, (void **)&file_base, &file_length)) {
		LOG_ERR("cannot find dsp file \"%s\"", adt_file_name);
		return -1;
	}

	if (file_length <= sizeof(struct adt_tag_info)) {
		return -1;
	}

	memcpy(&tmp_adt_tag_info, file_base + file_length - sizeof(struct adt_tag_info), sizeof(struct adt_tag_info));
	if (memcmp(tmp_adt_tag_info.tag, "TAG", 4) != 0) {
		return -1;
	}

	if (tmp_adt_tag_info.geq_list_offset == 0) {
		return -1;
	}

	p_geq_header = (struct adt_geq_header*)(file_base + tmp_adt_tag_info.geq_list_offset);

	for (int i = 0; i < tmp_adt_tag_info.geq_list_size/sizeof(struct adt_geq_header); i++) {
		SYS_LOG_INF("geq %s,%s,0x%x,0x%x\n", p_geq_header->flow_node_name,
			p_geq_header->geq_type_name, p_geq_header->offset, p_geq_header->size);
		if ((memcmp(p_geq_header->flow_node_name, flow_name, strlen(flow_name) + 1) == 0)
			&& (memcmp(p_geq_header->geq_type_name, geq_type_name, strlen(geq_type_name) + 1) == 0)) {
			*geq_params_ret = file_base + p_geq_header->offset;
			return p_geq_header->size;
		}
		p_geq_header++;
	}

	return 0;
}
*/

//return -1 means NOT matched
int adt_file_match_flow(const char * adt_file_name, const char * flow_name)
{
	char *file_base;
	int file_length;
	adt_tag_info tmp_adt_tag_info;
	adt_module_id* p_module_id;
	int find_module_ID = 0;

	if (sd_fmap(adt_file_name, (void **)&file_base, &file_length)) {
		LOG_ERR("cannot find dsp file \"%s\"", adt_file_name);
		return -1;
	}

	if (file_length <= sizeof(adt_tag_info)) {
		return -1;
	}

	memcpy(&tmp_adt_tag_info, file_base + file_length - sizeof(adt_tag_info), sizeof(adt_tag_info));
	if (memcmp(tmp_adt_tag_info.tag, "TAG", 4) != 0) {
		return -1;
	}

	if (tmp_adt_tag_info.flow_node_offset != 0) {
		p_module_id = (adt_module_id*)(file_base + tmp_adt_tag_info.flow_node_offset);
		for (int i = 0; i < tmp_adt_tag_info.flow_node_size/sizeof(adt_module_id); i++) {
			if (memcmp(p_module_id->flow_node_name, flow_name, strlen(flow_name) + 1) == 0) {
				find_module_ID = 1;
				break;
			}
			p_module_id++;
		}
	}
	if (find_module_ID == 1) {
		return p_module_id->flow_id;
	} else {
		return -1;
	}
}

