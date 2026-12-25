// SPDX-License-Identifier: BSD-2-Clause-Patent
// SM8475 GCC registers used by UFS, the same offsets as SM8450: transcribed as facts from the public Linux
// gcc-sm8450.c clock driver. SM8550 has this block at 0x77000 and other offsets within it.
#ifndef NATIVE_UFS_GCC_UFS_H
#define NATIVE_UFS_GCC_UFS_H

// Physical windows from the liuqin board DT (clock-controller@100000, ufshc@1d84000).
#define GCC_BASE                      0x00100000ULL
#define UFS_HC_BASE                   0x01d84000ULL
#define UFS_HC_SIZE                   0x3000ULL

#define GCC_UFS_WINDOW                0x87000
#define GCC_UFS_PHY_GDSCR             0x87004

#define GCC_UFS_PHY_AXI_ENABLE        0x87018
#define GCC_UFS_PHY_AHB_ENABLE        0x87020
#define GCC_UFS_PHY_TX_SYMBOL0_ENABLE 0x87024
#define GCC_UFS_PHY_RX_SYMBOL0_ENABLE 0x87028
#define GCC_UFS_PHY_UNIPRO_CORE_ENABLE 0x87064
#define GCC_UFS_PHY_ICE_CORE_ENABLE   0x8706c
#define GCC_UFS_PHY_PHY_AUX_ENABLE    0x870a4
#define GCC_UFS_PHY_RX_SYMBOL1_ENABLE 0x870c0
#define GCC_AGGRE_UFS_PHY_AXI_ENABLE  0x870d4

// NativeUfs sets this bit on branches the boot loader left off (ensureUfsClocks) and writes nothing else here.
#define GCC_UFS_BRANCH_ENABLE_BIT     0x1U

// gcc_ufs_phy_ahb_clk and gcc_aggre_ufs_phy_axi_clk have hardware clock gating (bit 1), so CLK_OFF=1 on an idle branch is normal.
// The reset and RPMh/TCSR/QMP-PHY programming are not represented here: their
// semantics are not qualified and NativeUfs must not write them speculatively.
#endif
