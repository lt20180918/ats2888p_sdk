#ifndef __SPINAND__H__
#define __SPINAND__H__

int spinand_storage_ioctl(const struct device *dev, uint8_t cmd, void *buff);

#ifdef CONFIG_SPINAND_TEST_FRAMEWORKS
int spinand_scan_delaychain(const struct device *dev);
int spinand_print_hardware_params(const struct device *dev);
int spinand_print_software_params(const struct device *dev);
int spinand_phy_page_test(const struct device *dev);
int spinand_phy_blk_erase_test(const struct device *dev, bool blks);
int spinand_read_single_page_test(const struct device *dev);
int spinand_write_single_page_test(const struct device *dev);
int spinand_ldl_page_readback_test(const struct device *dev);
int spinand_zonetbl_rotation(const struct device *dev);
int spinand_rewrite_zonetbl_test(const struct device *dev);
int spinand_erase_zonetbl_blk(const struct device *dev);
int spinand_api_boundary_test(const struct device *dev);
int spinand_read_speed_test(const struct device *dev, u8_t clk);
int spinand_write_speed_test(const struct device *dev, u8_t clk);
int spinand_pdlinit_time_cost(const struct device *dev);
int spinand_zonetbl_init_time_cost(const struct device *dev);
int spinand_read_write_udisk(const struct device *dev);
int spinand_multi_zonetbl_test(const struct device *dev);
#endif

#endif /* __SPINAND__H__ */
