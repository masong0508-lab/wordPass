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
};
#endif
