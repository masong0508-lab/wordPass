#ifndef WORDPASS_LONG_WORDS_H
#define WORDPASS_LONG_WORDS_H
// Curated supplemental recognition only. Original spellings and provenance
// accompany the A-Z game paths, normalized exactly as tools/lang/common.py.
// Sources attest words/forms; no artificial inflection or padding.
// The literary coinage is an intentional special challenge entry.
// Keep out of base WPD3 data, pass pools, hints and saved word buffers.
static const struct { int language; const char *word; } longWords[] = {
    { LANG_EN, "antidisestablishmentarianism" }, // antidisestablishmentarianism | Cambridge (existing)
    { LANG_EN, "floccinaucinihilipilification" }, // floccinaucinihilipilification | Cambridge (existing)
    { LANG_EN, "pneumonoultramicroscopicsilicovolcanoconiosis" }, // pneumonoultramicroscopicsilicovolcanoconiosis | https://dictionary.cambridge.org/us/dictionary/english/pneumonoultramicroscopicsilicovolcanoconiosis
    { LANG_EN, "osseocarnisanguineoviscericartilaginonervomedullary" }, // osseocarnisanguineoviscericartilaginonervomedullary | https://www.gutenberg.org/cache/epub/12803/pg12803-images.html (literary nonce, not ordinary dictionary headword)
    { LANG_EN, "dichlorodiphenyltrichloroethane" }, // dichlorodiphenyltrichloroethane | https://blog.collinsdictionary.com/language-lovers/the-longest-word-in-the-collins-english-dictionary/
    { LANG_EN, "electroencephalographically" }, // electroencephalographically | Collins article above
    { LANG_EN, "phosphatidylethanolamine" }, // phosphatidylethanolamine | Collins article above
    { LANG_EN, "cholangiopancreatography" }, // cholangiopancreatography | Collins article above
    { LANG_EN, "electrocardiographically" }, // electrocardiographically | Collins article above
    { LANG_EN, "supercalifragilisticexpialidocious" }, // supercalifragilisticexpialidocious | https://www.dictionary.com/articles/longest-english-words (playful coinage)
    { LANG_ES, "electroencefalografista" }, // electroencefalografista | RAE: https://webfrl.rae.es/BRAE_DB_PDF/TOMO_LXXI/CCLII/Enmiendas_adiciones_DRAE_15_34.pdf
    { LANG_ES, "electroencefalografico" }, // electroencefalográfico | RAE above
    { LANG_ES, "electroencefalografistas" }, // electroencefalografistas | https://en.wikipedia.org/wiki/Longest_words (Spanish)
    { LANG_ES, "anticonstitucionalmente" }, // anticonstitucionalmente | ibid.
    { LANG_ES, "otorrinolaringologista" }, // otorrinolaringologista | https://temporalraeweb.rae.es/dhle/otorrinolaringologista
    { LANG_FR, "anticonstitutionnellement" }, // anticonstitutionnellement | https://www.larousse.fr/dictionnaires/francais/anticonstitutionnellement/4013
    { LANG_FR, "desoxyribonucleoproteique" }, // désoxyribonucléoprotéique | https://lexiowl.com/fr/dictionnaire/ (Grammalecte-derived list)
    { LANG_FR, "electroconvulsivotherapie" }, // électroconvulsivothérapie | ibid.
    { LANG_FR, "oligoasthenoteratospermie" }, // oligoasthénotératospermie | ibid.
    { LANG_FR, "desinstitutionnalisation" }, // désinstitutionnalisation | ibid.
    { LANG_FR, "neuropsychopharmacologie" }, // neuropsychopharmacologie | ibid.
    { LANG_FR, "phosphatidylethanolamine" }, // phosphatidyléthanolamine | ibid.
    { LANG_FR, "electroencephalographie" }, // électroencéphalographie | ibid.
    { LANG_FR, "inconstitutionnellement" }, // inconstitutionnellement | ibid.
    { LANG_DE, "dienstleistungsunternehmen" }, // Dienstleistungsunternehmen | https://www.duden.de/rechtschreibung/Dienstleistungsunternehmen
    { LANG_DE, "rechtsanwaltsfachangestellter" }, // Rechtsanwaltsfachangestellter | https://nodixo.com/watch-your-language/blog/longest-words-28-languages/
    { LANG_DE, "bundesprasidentenstichwahlwiederholungsverschiebung" }, // Bundespräsidentenstichwahlwiederholungsverschiebung | https://en.wikipedia.org/wiki/Longest_words (German; Austrian word of the year 2016)
    { LANG_IT, "precipitevolissimevolmente" }, // precipitevolissimevolmente | https://www.treccani.it/vocabolario/precipitevolissimevolmente/
    { LANG_IT, "elettroencefalograficamente" }, // elettroencefalograficamente | https://en.wikipedia.org/wiki/Longest_words (Italian)
    { LANG_IT, "diclorodifeniltricloroetano" }, // diclorodifeniltricloroetano | ibid.
    { LANG_IT, "particolareggiatissimamente" }, // particolareggiatissimamente | ibid.
    { LANG_IT, "incontrovertibilissimamente" }, // incontrovertibilissimamente | ibid.
    { LANG_PT, "pneumoultramicroscopicossilicovulcanoconiotico" }, // pneumoultramicroscopicossilicovulcanoconiótico | https://www.infopedia.pt/dicionarios/lingua-portuguesa/pneumoultramicroscopicossilicovulcanoconi%C3%B3tico
    { LANG_PT, "pneumoultramicroscopicossilicovulcanoconiotica" }, // pneumoultramicroscopicossilicovulcanoconiótica | https://www.infopedia.pt/dicionarios/lingua-portuguesa/pneumoultramicroscopicossilicovulcanoconi%C3%B3tica
    { LANG_PT, "pneumoultramicroscopicossilicovulcanoconiose" }, // pneumoultramicroscopicossilicovulcanoconiose | https://www.infopedia.pt/dicionarios/lingua-portuguesa/pneumoultramicroscopicossilicovulcanoconiose
    { LANG_PT, "pneumoultramicroscopicossilicovulcanoconioses" }, // pneumoultramicroscopicossilicovulcanoconioses | https://www.infopedia.pt/dicionarios/lingua-portuguesa/pneumoultramicroscopicossilicovulcanoconioses
    { LANG_PT, "inconstitucionalissimamente" }, // inconstitucionalissimamente | https://en.wikipedia.org/wiki/Longest_words (Portuguese)
    { LANG_NL, "producentenverantwoordelijkheid" }, // producentenverantwoordelijkheid | https://nodixo.com/watch-your-language/blog/longest-words-28-languages/
    { LANG_NL, "vervoerdersaansprakelijkheidsverzekering" }, // vervoerdersaansprakelijkheidsverzekering | https://en.wikipedia.org/wiki/Longest_words (Dutch; OpenTaal)
    { LANG_NL, "bestuurdersaansprakelijkheidsverzekering" }, // bestuurdersaansprakelijkheidsverzekering | ibid.
    { LANG_NL, "overeenstemmingsbeoordelingsprocedures" }, // overeenstemmingsbeoordelingsprocedures | ibid.
    { LANG_NL, "meervoudigepersoonlijkheidsstoornissen" }, // meervoudigepersoonlijkheidsstoornissen | ibid. (Van Dale plural)
    { LANG_SV, "realisationsvinstbeskattning" }, // realisationsvinstbeskattning | https://en.wikipedia.org/wiki/Longest_words (Swedish; SAOL)
    { LANG_PL, "piecdziesieciogroszowka" }, // pięćdziesięciogroszówka | https://en.wikipedia.org/wiki/Longest_words (Polish)
    { LANG_PL, "dziewiecdziesieciokilkuletniemu" }, // dziewięćdziesięciokilkuletniemu | ibid. (attested inflected form)
    { LANG_DA, "arbejdsloshedsforsikring" }, // arbejdsløshedsforsikring | https://ordnet.dk/ddo/ordbog/i/netto?entry_id=11002323
    { LANG_DA, "repraesentativitetsheuristik" }, // repræsentativitetsheuristik | https://nodixo.com/watch-your-language/blog/longest-words-28-languages/
    { LANG_FI, "kyberturvallisuusanalyytikko" }, // kyberturvallisuusanalyytikko | https://nodixo.com/watch-your-language/blog/longest-words-28-languages/
    { LANG_FI, "kolmivaihekilowattituntimittari" }, // kolmivaihekilowattituntimittari | https://en.wikipedia.org/wiki/Longest_words (Finnish)
    { LANG_FI, "liikekannallepanotarkastuskierros" }, // liikekannallepanotarkastuskierros | ibid.
    { LANG_FI, "peruspalveluliikelaitoskuntayhtyma" }, // peruspalveluliikelaitoskuntayhtymä | ibid.
    { LANG_EN, "psychoneuroimmunology" }, // psychoneuroimmunology | https://nodixo.com/watch-your-language/blog/longest-words-28-languages/
    { LANG_ES, "hipopotomonstrosesquipedaliofobia" }, // hipopotomonstrosesquipedaliofobia | https://en.wikipedia.org/wiki/Longest_word_in_Spanish (playful medical term, not RAE headword)
    { LANG_ES, "esternocleidooccipitomastoideo" }, // esternocleidooccipitomastoideo | https://en.wikipedia.org/wiki/Longest_word_in_Spanish
    { LANG_ES, "hexakosioihexekontahexafobia" }, // hexakosioihexekontahexafobia | https://en.wikipedia.org/wiki/Longest_word_in_Spanish
    { LANG_FR, "electroencephalographique" }, // électroencéphalographique | https://www.larousse.fr/dictionnaires/francais/%C3%A9lectroenc%C3%A9phalographique/28254
    { LANG_FR, "electrocardiographique" }, // électrocardiographique | https://www.larousse.fr/index/dictionnaires/francais/e/5
    { LANG_IT, "stereoelettroencefalogramma" }, // stereoelettroencefalogramma | https://www.treccani.it/vocabolario/ricerca/elettroencefalogramma/
    { LANG_IT, "psiconeuroendocrinoimmunologia" }, // psiconeuroendocrinoimmunologia | https://edl.ecml.at/cs/Fun/Longest-words
    { LANG_PT, "anticonstitucionalissimamente" }, // anticonstitucionalissimamente | https://edl.ecml.at/cs/Fun/Longest-words
    { LANG_PL, "konstantynopolitanczykowianeczka" }, // konstantynopolitańczykowianeczka | https://edl.ecml.at/cs/Fun/Longest-words (unusual attested diminutive)
    // Public-domain ENABLE1 headwords already retained in tools/enable1.txt.
    // Exact source blob: 15995c93b39f88c2b1c5992721efedba90e7394a; no generated inflections or padding.
    { LANG_EN, "acetylcholinesterases" },
    { LANG_EN, "adrenocorticosteroids" },
    { LANG_EN, "adrenocorticotrophins" },
    { LANG_EN, "anthropomorphizations" },
    { LANG_EN, "antiauthoritarianisms" },
    { LANG_EN, "antiferromagnetically" },
    { LANG_EN, "buckminsterfullerenes" },
    { LANG_EN, "carboxymethylcellulose" },
    { LANG_EN, "carboxymethylcelluloses" },
    { LANG_EN, "clinicopathologically" },
    { LANG_EN, "compartmentalizations" },
    { LANG_EN, "constitutionalization" },
    { LANG_EN, "constitutionalizations" },
    { LANG_EN, "contemporaneousnesses" },
    { LANG_EN, "countercountermeasure" },
    { LANG_EN, "countercountermeasures" },
    { LANG_EN, "counterdemonstrations" },
    { LANG_EN, "counterinterpretation" },
    { LANG_EN, "counterinterpretations" },
    { LANG_EN, "counterrevolutionaries" },
    { LANG_EN, "deinstitutionalization" },
    { LANG_EN, "deinstitutionalizations" },
    { LANG_EN, "dendrochronologically" },
    { LANG_EN, "dichlorodifluoromethane" },
    { LANG_EN, "dichlorodifluoromethanes" },
    { LANG_EN, "disadvantageousnesses" },
    { LANG_EN, "disestablishmentarian" },
    { LANG_EN, "disestablishmentarians" },
    { LANG_EN, "electrocardiographies" },
    { LANG_EN, "electroencephalograms" },
    { LANG_EN, "electroencephalograph" },
    { LANG_EN, "electroencephalographer" },
    { LANG_EN, "electroencephalographers" },
    { LANG_EN, "electroencephalographic" },
    { LANG_EN, "electroencephalographies" },
    { LANG_EN, "electroencephalographs" },
    { LANG_EN, "electroencephalography" },
    { LANG_EN, "electromyographically" },
    { LANG_EN, "electrophysiologically" },
    { LANG_EN, "electroretinographies" },
    { LANG_EN, "encephalomyocarditises" },
    { LANG_EN, "establishmentarianism" },
    { LANG_EN, "establishmentarianisms" },
    { LANG_EN, "ethylenediaminetetraacetate" },
    { LANG_EN, "ethylenediaminetetraacetates" },
    { LANG_EN, "extraterritorialities" },
    { LANG_EN, "hexamethylenetetramine" },
    { LANG_EN, "hexamethylenetetramines" },
    { LANG_EN, "hypercholesterolemias" },
    { LANG_EN, "hypersusceptibilities" },
    { LANG_EN, "immunocytochemistries" },
    { LANG_EN, "immunoelectrophoreses" },
    { LANG_EN, "immunoelectrophoresis" },
    { LANG_EN, "immunoelectrophoretic" },
    { LANG_EN, "immunoelectrophoretically" },
    { LANG_EN, "immunohistochemistries" },
    { LANG_EN, "incomprehensibilities" },
    { LANG_EN, "incomprehensiblenesses" },
    { LANG_EN, "indistinguishabilities" },
    { LANG_EN, "indistinguishableness" },
    { LANG_EN, "indistinguishablenesses" },
    { LANG_EN, "institutionalizations" },
    { LANG_EN, "interchangeablenesses" },
    { LANG_EN, "intercomprehensibilities" },
    { LANG_EN, "intercomprehensibility" },
    { LANG_EN, "interconvertibilities" },
    { LANG_EN, "internationalizations" },
    { LANG_EN, "intersubstitutabilities" },
    { LANG_EN, "intersubstitutability" },
    { LANG_EN, "keratoconjunctivitides" },
    { LANG_EN, "keratoconjunctivitises" },
    { LANG_EN, "meningoencephalitides" },
    { LANG_EN, "microelectrophoretically" },
    { LANG_EN, "microminiaturizations" },
    { LANG_EN, "microspectrophotometer" },
    { LANG_EN, "microspectrophotometers" },
    { LANG_EN, "microspectrophotometric" },
    { LANG_EN, "microspectrophotometries" },
    { LANG_EN, "microspectrophotometry" },
    { LANG_EN, "multidimensionalities" },
    { LANG_EN, "neuroendocrinological" },
    { LANG_EN, "neuroendocrinologists" },
    { LANG_EN, "nondenominationalisms" },
    { LANG_EN, "nonrepresentationalism" },
    { LANG_EN, "nonrepresentationalisms" },
    { LANG_EN, "otorhinolaryngological" },
    { LANG_EN, "otorhinolaryngologies" },
    { LANG_EN, "otorhinolaryngologist" },
    { LANG_EN, "otorhinolaryngologists" },
    { LANG_EN, "overcommercialization" },
    { LANG_EN, "overcommercializations" },
    { LANG_EN, "overintellectualization" },
    { LANG_EN, "overintellectualizations" },
    { LANG_EN, "overintellectualizing" },
    { LANG_EN, "philoprogenitivenesses" },
    { LANG_EN, "phosphatidylethanolamines" },
    { LANG_EN, "phosphoglyceraldehyde" },
    { LANG_EN, "phosphoglyceraldehydes" },
    { LANG_EN, "photolithographically" },
    { LANG_EN, "photophosphorylations" },
    { LANG_EN, "pseudocholinesterases" },
    { LANG_EN, "pseudosophistications" },
    { LANG_EN, "psychopharmacological" },
    { LANG_EN, "psychopharmacologists" },
    { LANG_EN, "psychophysiologically" },
    { LANG_EN, "psychotherapeutically" },
    { LANG_EN, "reinstitutionalization" },
    { LANG_EN, "reinstitutionalizations" },
    { LANG_EN, "spectrophotometrically" },
    { LANG_EN, "stereomicroscopically" },
    { LANG_EN, "straightforwardnesses" },
    { LANG_EN, "tetrahydrocannabinols" },
    { LANG_EN, "unconstitutionalities" },
    { LANG_EN, "undemonstrativenesses" },
    { LANG_EN, "unexceptionablenesses" },
    { LANG_EN, "unrepresentativenesses" },
    // Additional attested long-word challenges; no artificial padding.
    { LANG_DA, "arbejdsmarkedsuddannelse" }, // arbejdsmarkedsuddannelse | https://www.ordnet.dk/ddo/ordbog/arbejdsmarkedsuddannelse?entry_id=11002339
    { LANG_DA, "erhvervsgrunduddannelse" }, // erhvervsgrunduddannelse | https://www.ordnet.dk/ddo/ordbog/egu?entry_id=11011660
    { LANG_DE, "geschwindigkeitsbeschrankung" }, // Geschwindigkeitsbeschränkung | https://www.duden.de/rechtschreibung/Geschwindigkeitsbeschraenkung
    { LANG_DE, "geschwindigkeitskontrolle" }, // Geschwindigkeitskontrolle | https://www.duden.de/rechtschreibung/Geschwindigkeitskontrolle
    { LANG_DE, "kraftfahrzeugversicherung" }, // Kraftfahrzeugversicherung | https://www.duden.de/rechtschreibung/Kraftfahrzeugversicherung
    { LANG_DE, "geschwindigkeitsbegrenzung" }, // Geschwindigkeitsbegrenzung | https://edl.ecml.at/cy/Fun/Longest-words
    { LANG_FR, "intergouvernementalisation" }, // intergouvernementalisation | https://edl.ecml.at/cy/Fun/Longest-words
    { LANG_NL, "kindercarnavalsoptochtvoorbereidingswerkzaamheden" }, // kindercarnavalsoptochtvoorbereidingswerkzaamheden | https://edl.ecml.at/cy/Fun/Longest-words (attested compound challenge)
    { LANG_FI, "lentokonesuihkuturbiinimoottoriapumekaanikkoaliupseerioppilas" }, // lentokonesuihkuturbiinimoottoriapumekaanikkoaliupseerioppilas | https://edl.ecml.at/cy/Fun/Longest-words (technical compound challenge)
    { LANG_EN, "pseudopseudohypoparathyroidism" }, // pseudopseudohypoparathyroidism | https://edl.ecml.at/cy/Fun/Longest-words
    { LANG_ES, "contrarrevolucionario" }, // contrarrevolucionario | https://edl.ecml.at/cy/Fun/Longest-words
    // Dictionary-listed headwords and explicitly listed inflections.
    { LANG_DA, "menneskerettighedskonvention" }, // menneskerettighedskonvention | https://ordnet.dk/ddo/ordbog/i/konvention?entry_id=40003176
    { LANG_DA, "menneskerettighedskonventionen" }, // menneskerettighedskonventionen | https://ordnet.dk/ddo/ordbog/i/konvention?entry_id=40003176
    { LANG_DA, "menneskerettighedskonventioner" }, // menneskerettighedskonventioner | https://ordnet.dk/ddo/ordbog/i/konvention?entry_id=40003176
    { LANG_DA, "menneskerettighedskonventionerne" }, // menneskerettighedskonventionerne | https://ordnet.dk/ddo/ordbog/i/konvention?entry_id=40003176
    { LANG_DA, "menneskerettighedserklaering" }, // menneskerettighedserklæring | https://www.ordnet.dk/ddo/ordbog/st%C3%A5/menneskerettighed?def_id=21052314&entry_id=11033219
    { LANG_DA, "menneskerettighedsforkaemper" }, // menneskerettighedsforkæmper | https://www.ordnet.dk/ddo/ordbog/st%C3%A5/menneskerettighed?def_id=21052314&entry_id=11033219
    { LANG_DA, "menneskerettighedsorganisation" }, // menneskerettighedsorganisation | https://www.ordnet.dk/ddo/ordbog/st%C3%A5/menneskerettighed?def_id=21052314&entry_id=11033219
    { LANG_PL, "elektroencefalograficzny" }, // elektroencefalograficzny | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficzne" }, // elektroencefalograficzne | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficzna" }, // elektroencefalograficzna | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficznego" }, // elektroencefalograficznego | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficznej" }, // elektroencefalograficznej | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficznemu" }, // elektroencefalograficznemu | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficznym" }, // elektroencefalograficznym | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficzni" }, // elektroencefalograficzni | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficznych" }, // elektroencefalograficznych | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_PL, "elektroencefalograficznymi" }, // elektroencefalograficznymi | https://wsjp.pl/haslo/podglad/64846/elektroencefalograficzny
    { LANG_SV, "arbetsmarknadsutbildning" }, // arbetsmarknadsutbildning | https://svenska.se/?activeTab=alla&q=studiebekant
    { LANG_IT, "elettrocardiograficamente" }, // elettrocardiograficamente | https://www.treccani.it/enciclopedia/cadavere_%28Universo-del-Corpo%29/
    { LANG_IT, "elettroencefalografico" }, // elettroencefalografico | https://www.treccani.it/vocabolario/elettroencefalografico/
    { LANG_IT, "elettroencefalografici" }, // elettroencefalografici | https://www.treccani.it/vocabolario/elettroencefalografico/
    // Exact compound and inflected forms attested in Swedish/Finnish public legislation.
    { LANG_SV, "arbetsloshetsforsakring" }, // arbetslöshetsförsäkring | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/lag-2024506-om-arbetsloshetsforsakring_sfs-2024-506/
    { LANG_SV, "arbetsloshetsforsakringens" }, // arbetslöshetsförsäkringens | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/lag-2024506-om-arbetsloshetsforsakring_sfs-2024-506/
    { LANG_SV, "arbetsloshetsforsakringen" }, // arbetslöshetsförsäkringen | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/lag-2024506-om-arbetsloshetsforsakring_sfs-2024-506/
    { LANG_SV, "inkomstbortfallsforsakring" }, // inkomstbortfallsförsäkring | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/lag-2024506-om-arbetsloshetsforsakring_sfs-2024-506/
    { LANG_SV, "arbetsloshetsersattning" }, // arbetslöshetsersättning | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/lag-2024506-om-arbetsloshetsforsakring_sfs-2024-506/
    { LANG_SV, "socialforsakringsbalken" }, // socialförsäkringsbalken | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/lag-2024506-om-arbetsloshetsforsakring_sfs-2024-506/
    { LANG_SV, "arbetsloshetskassorna" }, // arbetslöshetskassorna | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/lag-2024506-om-arbetsloshetsforsakring_sfs-2024-506/
    { LANG_SV, "socialforsakringsskyddet" }, // socialförsäkringsskyddet | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/socialforsakringsbalk-2010110_sfs-2010-110/
    { LANG_SV, "rehabiliteringsersattning" }, // rehabiliteringsersättning | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/socialforsakringsbalk-2010110_sfs-2010-110/
    { LANG_SV, "merkostnadsersattning" }, // merkostnadsersättning | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/socialforsakringsbalk-2010110_sfs-2010-110/
    { LANG_SV, "aldreforsorjningsstod" }, // äldreförsörjningsstöd | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/socialforsakringsbalk-2010110_sfs-2010-110/
    { LANG_SV, "miljobedomningsforordning" }, // miljöbedömningsförordning | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/miljobedomningsforordning-2017966_sfs-2017-966/
    { LANG_SV, "miljokonsekvensbeskrivningen" }, // miljökonsekvensbeskrivningen | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/miljobedomningsforordning-2017966_sfs-2017-966/
    { LANG_SV, "miljokonsekvensbeskrivningens" }, // miljökonsekvensbeskrivningens | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/miljobedomningsforordning-2017966_sfs-2017-966/
    { LANG_SV, "miljokonsekvensbeskrivning" }, // miljökonsekvensbeskrivning | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/forordning-1991738-om_sfs-1991-738/
    { LANG_SV, "miljokonsekvensbeskrivningar" }, // miljökonsekvensbeskrivningar | https://www.riksdagen.se/sv/dokument-och-lagar/dokument/svensk-forfattningssamling/forordning-1991738-om_sfs-1991-738/
    { LANG_FI, "tyottomyysvakuutusmaksu" }, // työttömyysvakuutusmaksu | https://www.finlex.fi/fi/lainsaadanto/1998/555
    { LANG_FI, "tyottomyysvakuutusmaksun" }, // työttömyysvakuutusmaksun | https://www.finlex.fi/fi/lainsaadanto/1998/555
    { LANG_FI, "tyottomyysvakuutusmaksujen" }, // työttömyysvakuutusmaksujen | https://www.finlex.fi/fi/lainsaadanto/1998/555
    { LANG_FI, "verovahennyskelpoisuus" }, // verovähennyskelpoisuus | https://www.finlex.fi/fi/lainsaadanto/1998/555
    { LANG_FI, "sairausvakuutusmaksujen" }, // sairausvakuutusmaksujen | https://www.finlex.fi/fi/lainsaadanto/2025/1026
    { LANG_FI, "sairausvakuutusmaksun" }, // sairausvakuutusmaksun | https://www.finlex.fi/fi/lainsaadanto/2025/1026
    { LANG_FI, "kunnallisverotuksessa" }, // kunnallisverotuksessa | https://www.finlex.fi/fi/lainsaadanto/2025/1026
    { LANG_FI, "ymparistovaikutuksista" }, // ympäristövaikutuksista | https://www.finlex.fi/fi/lainsaadanto/2017/252
    { LANG_FI, "arviointimenettelyssa" }, // arviointimenettelyssä | https://www.finlex.fi/fi/lainsaadanto/2017/252
    { LANG_FI, "ammattikorkeakoulututkinto" }, // ammattikorkeakoulututkinto | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "ammattikorkeakoulututkinnon" }, // ammattikorkeakoulututkinnon | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "ammattikorkeakoulututkintoon" }, // ammattikorkeakoulututkintoon | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "ammattikorkeakoulututkintoja" }, // ammattikorkeakoulututkintoja | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "ammattikorkeakoulututkinnot" }, // ammattikorkeakoulututkinnot | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "ammattikorkeakouluopetuksena" }, // ammattikorkeakouluopetuksena | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "erikoistumiskoulutusta" }, // erikoistumiskoulutusta | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "taydennyskoulutuksena" }, // täydennyskoulutuksena | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "opettajankoulutukseen" }, // opettajankoulutukseen | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "terveydenhoitajakoulutuksen" }, // terveydenhoitajakoulutuksen | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "terveydenhoitajakoulutusta" }, // terveydenhoitajakoulutusta | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "korkeakoulututkintojen" }, // korkeakoulututkintojen | https://www.finlex.fi/fi/lainsaadanto/2014/932
    { LANG_FI, "opettajankoulutusopintoihin" }, // opettajankoulutusopintoihin | https://www.finlex.fi/fi/lainsaadanto/2003/352
    { LANG_FI, "opettajankoulutusopintojen" }, // opettajankoulutusopintojen | https://www.finlex.fi/fi/lainsaadanto/2003/352
    { LANG_FI, "ammattikorkeakoulututkinnoista" }, // ammattikorkeakoulututkinnoista | https://www.finlex.fi/fi/lainsaadanto/saadoskokoelma/1995/255
    { LANG_FI, "ammattikorkeakouluopintojen" }, // ammattikorkeakouluopintojen | https://www.finlex.fi/fi/lainsaadanto/saadoskokoelma/1995/255
    { LANG_FI, "ammattikorkeakouluopinnoilla" }, // ammattikorkeakouluopinnoilla | https://www.finlex.fi/fi/lainsaadanto/saadoskokoelma/1995/255
    { LANG_FI, "ammattikorkeakouluopintoja" }, // ammattikorkeakouluopintoja | https://www.finlex.fi/fi/lainsaadanto/saadoskokoelma/1995/255
};
#endif
