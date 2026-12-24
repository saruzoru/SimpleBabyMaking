// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Names.h"

namespace SBM::Names
{
    namespace
    {
        struct Table
        {
            std::string_view                key;
            std::vector<std::string_view>   female;
            std::vector<std::string_view>   male;
        };

        const std::vector<Table>& Tables()
        {
            static const std::vector<Table> t{
                { "nord",
                    { "Asta", "Brenna", "Dagrun", "Eldrid", "Frida", "Gerda", "Hilda", "Inge", "Jora", "Katla",
                        "Liv", "Rannva", "Signe", "Sunna", "Thyra", "Ylva" },
                    { "Agnar", "Bjarne", "Eirik", "Gunnar", "Haldor", "Ivar", "Jorund", "Leif", "Orvar",
                        "Rolf", "Skeld", "Stig", "Torvald", "Ulf", "Vidar", "Yngvar" } },
                { "imperial",
                    { "Aelia", "Cassia", "Claudia", "Domitia", "Flavia", "Junia", "Livia", "Lucilla", "Marcia",
                        "Petronia", "Sabina", "Valeria" },
                    { "Aulus", "Cassius", "Decimus", "Gaius", "Lucius", "Marius", "Quintus", "Septimus",
                        "Tiberius", "Titus", "Varro", "Vitus" } },
                { "breton",
                    { "Adele", "Bernadette", "Celeste", "Elise", "Genevieve", "Isabeau", "Laurette", "Margot",
                        "Odette", "Rosalie", "Sabine", "Yvette" },
                    { "Alain", "Bastien", "Benoit", "Edric", "Etienne", "Gaston", "Julien", "Laurent",
                        "Marcel", "Olivier", "Remy", "Thierry" } },
                { "redguard",
                    { "Azhira", "Dalisa", "Farrah", "Inzara", "Jemina", "Kiva", "Nadira", "Rahni", "Safira",
                        "Tahira", "Yasha", "Zeyna" },
                    { "Azad", "Dahir", "Farid", "Hazir", "Jawad", "Kasim", "Nadir", "Rahim", "Sadir", "Tahir",
                        "Yazid", "Zahir" } },
                { "highelf",
                    { "Aranwen", "Calirra", "Estara", "Faralie", "Ilmarie", "Lorenya", "Nirwen", "Sinyarie",
                        "Tanamire", "Vanaria" },
                    { "Aldaril", "Calcano", "Earendur", "Farandil", "Hendaril", "Linwe", "Ondaril", "Sanyon",
                        "Tarandil", "Velandil" } },
                { "woodelf",
                    { "Aerin", "Brelwen", "Dirael", "Eraneth", "Gwinith", "Ithiel", "Lothwen", "Nimri",
                        "Selwyn", "Thaelin" },
                    { "Arandil", "Borvir", "Denthor", "Eradan", "Findor", "Galdir", "Lagoril", "Malbor",
                        "Nedhel", "Thorndil" } },
                { "darkelf",
                    { "Aldesi", "Bralsa", "Dalami", "Dralora", "Felara", "Ilmeni", "Malvasi", "Nerile",
                        "Sedura", "Tivela", "Uvele", "Vilyni" },
                    { "Adril", "Boderi", "Dalvyn", "Drelas", "Felvan", "Garvyn", "Ilver", "Llaro", "Nevyn",
                        "Relam", "Tedril", "Varon" } },
                { "orc",
                    { "Agrash", "Bazgra", "Dulug", "Gashna", "Grula", "Kharzug", "Mogdra", "Murob", "Sharga",
                        "Uzka" },
                    { "Bogrum", "Dumag", "Ghorbash", "Gromm", "Karzag", "Lurog", "Mazgro", "Olur", "Shagrol",
                        "Yargol" } },
                { "khajiit",
                    { "Ashira", "Dahrani", "Ishanji", "Khazura", "Mahra", "Nisabi", "Rasheeda", "Shazra",
                        "Tsabhi", "Zahrasha" },
                    { "Dro'zhan", "J'kar", "Jo'ran", "Kharjan", "M'dasha", "Ma'zir", "Ri'darsh", "S'vari",
                        "Tsradin", "Zarrash" } },
                { "argonian",
                    { "Ajim-Ei", "Deesh-Mei", "Keesa", "Little-Reed", "Mim-Jasa", "Neesha", "Olink-Mei",
                        "Sings-To-Frogs", "Wanan-Dei", "Xil-Ra" },
                    { "Asum-Ra", "Beek-Tei", "Dan-Ru", "Gin-Ulm", "Hides-In-Mud", "Jaraleet", "Otumeel",
                        "Quick-Tail", "Tun-Zeeus", "Weebam-Kur" } },
            };
            return t;
        }
    }

    std::string Random(std::string_view a_raceKey, bool a_female, std::mt19937& a_rng)
    {
        const auto& tables = Tables();
        const Table* table = &tables.front();
        for (const auto& t : tables) {
            if (t.key == a_raceKey) {
                table = &t;
                break;
            }
        }
        const auto& list = a_female ? table->female : table->male;
        std::uniform_int_distribution<std::size_t> pick(0, list.size() - 1);
        return std::string(list[pick(a_rng)]);
    }
}
