/*
    __name__ = "Motion Manager"
    __author__ = "VegaS"
    __date__ = "2020-01-12"
    __version__ = "4.3"
*/

#pragma once
#include <string>
#include <vector>

namespace PlayerSettingsModuleLoading
{

const std::vector<std::string> kGrannyFiles =
{
	"d:/ymir work/monster/metinstone/metinstone_01.gr2",
	"d:/ymir work/monster/stray_dog/stray_dog.gr2",
	"d:/ymir work/monster/stray_dog/stray_dog_lod_01.gr2",
	"d:/ymir work/monster/wild_boar/red_wild_boar.gr2",
	"d:/ymir work/monster/wolf/wolf_gray.gr2",
	"d:/ymir work/npc2/privateshop/privateshop.gr2",
	"d:/ymir work/npc2/privateshop/privateshop_.gr2",
	"d:/ymir work/monster/metinstone_02/metinstone_10.gr2",
};

const std::vector<std::string> kDeferredGrannyFiles =
{
	"d:/ymir work/pc/assassin/assassin_5_1.gr2",
	"d:/ymir work/pc/assassin/assassin_5_1_lod_02.gr2",
	"d:/ymir work/pc/assassin/assassin_5_1_lod_03.gr2",
	"d:/ymir work/pc/assassin/assassin_6_1.gr2",
	"d:/ymir work/pc/assassin/assassin_6_1_lod_02.gr2",
	"d:/ymir work/pc/assassin/assassin_6_1_lod_03.gr2",
	"d:/ymir work/pc/assassin/assassin_7_1.gr2",
	"d:/ymir work/pc/assassin/assassin_7_1_lod_02.gr2",
	"d:/ymir work/pc/assassin/assassin_7_1_lod_03.gr2",
	"d:/ymir work/pc/shaman/shaman_5_1.gr2",
	"d:/ymir work/pc/shaman/shaman_5_1_lod_02.gr2",
	"d:/ymir work/pc/shaman/shaman_5_1_lod_03.gr2",
	"d:/ymir work/pc/shaman/shaman_6_1.gr2",
	"d:/ymir work/pc/shaman/shaman_6_1_lod_02.gr2",
	"d:/ymir work/pc/shaman/shaman_6_1_lod_03.gr2",
	"d:/ymir work/pc/shaman/shaman_7_1.gr2",
	"d:/ymir work/pc/shaman/shaman_7_1_lod_02.gr2",
	"d:/ymir work/pc/shaman/shaman_7_1_lod_03.gr2",
	"d:/ymir work/pc/sura/sura_5_1.gr2",
	"d:/ymir work/pc/sura/sura_5_1_lod_02.gr2",
	"d:/ymir work/pc/sura/sura_5_1_lod_03.gr2",
	"d:/ymir work/pc/sura/sura_6_1.gr2",
	"d:/ymir work/pc/sura/sura_6_1_lod_02.gr2",
	"d:/ymir work/pc/sura/sura_6_1_lod_03.gr2",
	"d:/ymir work/pc/sura/sura_7_1.gr2",
	"d:/ymir work/pc/sura/sura_7_1_lod_02.gr2",
	"d:/ymir work/pc/sura/sura_7_1_lod_03.gr2",
	"d:/ymir work/pc/warrior/warrior_5_1.gr2",
	"d:/ymir work/pc/warrior/warrior_5_1_lod_02.gr2",
	"d:/ymir work/pc/warrior/warrior_5_1_lod_03.gr2",
	"d:/ymir work/pc/warrior/warrior_6_1.gr2",
	"d:/ymir work/pc/warrior/warrior_6_1_lod_02.gr2",
	"d:/ymir work/pc/warrior/warrior_6_1_lod_03.gr2",
	"d:/ymir work/pc/warrior/warrior_7_1.gr2",
	"d:/ymir work/pc/warrior/warrior_7_1_lod_02.gr2",
	"d:/ymir work/pc/warrior/warrior_7_1_lod_03.gr2",
	"d:/ymir work/pc2/assassin/assassin_5_1.gr2",
	"d:/ymir work/pc2/assassin/assassin_5_1_lod_02.gr2",
	"d:/ymir work/pc2/assassin/assassin_5_1_lod_03.gr2",
	"d:/ymir work/pc2/assassin/assassin_6_1.gr2",
	"d:/ymir work/pc2/assassin/assassin_6_1_lod_02.gr2",
	"d:/ymir work/pc2/assassin/assassin_6_1_lod_03.gr2",
	"d:/ymir work/pc2/assassin/assassin_7_1.gr2",
	"d:/ymir work/pc2/assassin/assassin_7_1_lod_02.gr2",
	"d:/ymir work/pc2/assassin/assassin_7_1_lod_03.gr2",
	"d:/ymir work/pc2/shaman/shaman_5_1.gr2",
	"d:/ymir work/pc2/shaman/shaman_5_1_lod_02.gr2",
	"d:/ymir work/pc2/shaman/shaman_5_1_lod_03.gr2",
	"d:/ymir work/pc2/shaman/shaman_6_1.gr2",
	"d:/ymir work/pc2/shaman/shaman_6_1_lod_02.gr2",
	"d:/ymir work/pc2/shaman/shaman_6_1_lod_03.gr2",
	"d:/ymir work/pc2/shaman/shaman_7_1.gr2",
	"d:/ymir work/pc2/shaman/shaman_7_1_lod_02.gr2",
	"d:/ymir work/pc2/shaman/shaman_7_1_lod_03.gr2",
	"d:/ymir work/pc2/sura/sura_5_1.gr2",
	"d:/ymir work/pc2/sura/sura_5_1_lod_02.gr2",
	"d:/ymir work/pc2/sura/sura_5_1_lod_03.gr2",
	"d:/ymir work/pc2/sura/sura_6_1.gr2",
	"d:/ymir work/pc2/sura/sura_6_1_lod_02.gr2",
	"d:/ymir work/pc2/sura/sura_6_1_lod_03.gr2",
	"d:/ymir work/pc2/sura/sura_7_1.gr2",
	"d:/ymir work/pc2/sura/sura_7_1_lod_02.gr2",
	"d:/ymir work/pc2/sura/sura_7_1_lod_03.gr2",
	"d:/ymir work/pc2/warrior/warrior_5_1.gr2",
	"d:/ymir work/pc2/warrior/warrior_5_1_lod_02.gr2",
	"d:/ymir work/pc2/warrior/warrior_5_1_lod_03.gr2",
	"d:/ymir work/pc2/warrior/warrior_6_1.gr2",
	"d:/ymir work/pc2/warrior/warrior_6_1_lod_02.gr2",
	"d:/ymir work/pc2/warrior/warrior_6_1_lod_03.gr2",
	"d:/ymir work/pc2/warrior/warrior_7_1.gr2",
	"d:/ymir work/pc2/warrior/warrior_7_1_lod_02.gr2",
        "d:/ymir work/pc2/warrior/warrior_7_1_lod_03.gr2",
};

} // namespace PlayerSettingsModuleLoading
