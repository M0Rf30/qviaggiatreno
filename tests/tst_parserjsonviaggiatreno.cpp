#include <QtTest>

#include "parser_json_viaggiatreno.h"

class TstParserJsonViaggiaTreno : public QObject
{
    Q_OBJECT

private slots:
    void cercaNumeroOggetto()
    {
        const auto corse = parseCercaNumeroTreno(
            R"({"numeroTreno":25526,"codLocOrig":"S01700","descLocOrig":"MILANO CENTRALE",)"
            R"("dataPartenza":"2026-12-03","millisDataPartenza":"1796252400000"})");
        QCOMPARE(corse.size(), 1);
        QCOMPARE(corse.first().numero, QString("25526"));
        QCOMPARE(corse.first().codiceOrigine, QString("S01700"));
        QCOMPARE(corse.first().descrizioneOrigine, QString("MILANO CENTRALE"));
        QCOMPARE(corse.first().millisPartenza, qint64(1796252400000));
    }

    void cercaNumeroArrayEVuoto()
    {
        const auto corse = parseCercaNumeroTreno(
            R"([{"numeroTreno":1,"codLocOrig":"S01700","millisDataPartenza":"1"},)"
            R"({"numeroTreno":1,"codLocOrig":"S01645","millisDataPartenza":"2"}])");
        QCOMPARE(corse.size(), 2);
        QCOMPARE(corse.last().codiceOrigine, QString("S01645"));
        QVERIFY(parseCercaNumeroTreno("").isEmpty());
        QVERIFY(parseCercaNumeroTreno("   ").isEmpty());
    }

    void andamentoFermateSoppresseInOrdineDiPercorso()
    {
        //forma reale: categoria vuota e categoriaDescrizione null, la categoria è solo in compNumeroTreno
        AndamentoTreno a;
        QVERIFY(parseAndamentoTreno(
            R"({"numeroTreno":9651,"categoria":"","categoriaDescrizione":null,"compNumeroTreno":" FR 9651",)"
            R"("origine":"A","destinazione":"C","ritardo":7,"arrivato":false,)"
            R"("fermate":[)"
            R"({"stazione":"A","id":"S1","progressivo":1,"programmata":1,"partenza_teorica":1,"arrivo_teorico":null,"effettiva":1,"ritardo":0},)"
            R"({"stazione":"C","id":"S3","progressivo":3,"programmata":3,"partenza_teorica":null,"arrivo_teorico":3,"effettiva":null,"ritardo":0}],)"
            R"("fermateSoppresse":[{"stazione":"B","id":"S2","progressivo":2,"programmata":2}]})",
            a));
        QCOMPARE(a.categoria, QString("FR"));
        QCOMPARE(a.ritardo, 7);
        QCOMPARE(a.fermate.size(), 3);
        QCOMPARE(a.fermate.at(0).partenzaProgrammataMillis, qint64(1));
        QCOMPARE(a.fermate.at(0).partenzaRealeMillis, qint64(1));
        QCOMPARE(a.fermate.at(2).arrivoProgrammatoMillis, qint64(3));
        QCOMPARE(a.fermate.at(1).stazione, QString("B"));
        QVERIFY(a.fermate.at(1).soppressa);
        QVERIFY(!a.fermate.at(2).soppressa);
    }

    void andamentoPortaCodiceCorsa()
    {
        AndamentoTreno a;
        QVERIFY(parseAndamentoTreno(
            R"({"numeroTreno":9723,"idOrigine":"S01700","dataPartenzaTreno":1796511600000,"fermate":[]})", a));
        QCOMPARE(a.codiceOrigine, QString("S01700"));
        QCOMPARE(a.dataPartenzaMillis, qint64(1796511600000));
        QCOMPARE(a.codiceCorsa(), QString("S01700;1796511600000"));
        AndamentoTreno senzaData;
        QVERIFY(parseAndamentoTreno(R"({"numeroTreno":1,"idOrigine":"S01700","fermate":[]})", senzaData));
        QCOMPARE(senzaData.codiceCorsa(), QString("S01700"));
    }

    void categoriaDaCompNumeroTreno()
    {
        AndamentoTreno a;
        QVERIFY(parseAndamentoTreno(
            R"({"numeroTreno":9723,"categoria":"","categoriaDescrizione":null,"compNumeroTreno":" FR 9723","fermate":[]})", a));
        QCOMPARE(a.categoria, QString("FR"));

        //se la categoria c'è non si guarda compNumeroTreno; senza nessuna delle due resta vuota
        AndamentoTreno reg;
        QVERIFY(parseAndamentoTreno(
            R"({"numeroTreno":2914,"categoriaDescrizione":"REG","compNumeroTreno":"REG 2914","fermate":[]})", reg));
        QCOMPARE(reg.categoria, QString("REG"));
        AndamentoTreno nessuna;
        QVERIFY(parseAndamentoTreno(R"({"numeroTreno":1,"categoria":"","compNumeroTreno":"1","fermate":[]})", nessuna));
        QVERIFY(nessuna.categoria.isEmpty());
    }

    void dataTabelloneUsaOffsetRealeDiRoma()
    {
        if (!fusoRoma().isValid())
            QSKIP("database dei fusi orari non disponibile");
        //gennaio: ora solare; il fuso del sistema non conta
        const QDateTime inverno(QDate(2026, 1, 15), QTime(10, 30), QTimeZone::utc());
        QCOMPARE(dataTabellone(inverno),
                 QString::fromUtf8("Thu Jan 15 2026 11:30:00 GMT+0100 (Ora standard dell’Europa centrale)"));
        //luglio: ora legale
        const QDateTime estate(QDate(2026, 7, 15), QTime(10, 30), QTimeZone::utc());
        QCOMPARE(dataTabellone(estate),
                 QString::fromUtf8("Wed Jul 15 2026 12:30:00 GMT+0200 (Ora legale dell’Europa centrale)"));
    }

    void andamentoCancellatoENonPartito()
    {
        AndamentoTreno cancellato;
        QVERIFY(parseAndamentoTreno(R"({"numeroTreno":1955,"subTitle":"Treno cancellato","fermate":[]})", cancellato));
        QVERIFY(cancellato.cancellato);

        AndamentoTreno deviato;
        QVERIFY(parseAndamentoTreno(R"({"numeroTreno":1955,"subTitle":"Percorso deviato","nonPartito":true,"fermate":[]})", deviato));
        QVERIFY(!deviato.cancellato);
        QVERIFY(deviato.nonPartito);
    }

    void andamentoVuotoNonEUnOggetto()
    {
        AndamentoTreno a;
        QVERIFY(!parseAndamentoTreno("", a));
        QVERIFY(!parseAndamentoTreno("[]", a));
    }

    void autocompletaStazione()
    {
        const auto stazioni = parseAutocompletaStazione("MILANO CENTRALE|S01700\nsenza separatore\n|S00000\nLAVENO|S01747\n");
        QCOMPARE(stazioni.size(), 2);
        QCOMPARE(stazioni.first().nome, QString("MILANO CENTRALE"));
        QCOMPARE(stazioni.last().codice, QString("S01747"));
    }

    void tabelloneRitardoNullEOperatore()
    {
        const auto treni = parseTabellone(
            R"([{"numeroTreno":9650,"categoriaDescrizione":" REG","destinazione":"MILANO CADORNA",)"
            R"("codOrigine":"S01700","dataPartenzaTreno":1,"orarioPartenza":2,"ritardo":null,)"
            R"("binarioEffettivoPartenzaDescrizione":"3","nonPartito":false},)"
            R"({"numeroTreno":9651,"categoriaDescrizione":" FR","destinazione":"ROMA TERMINI",)"
            R"("codOrigine":"S01700","dataPartenzaTreno":1,"orarioPartenza":2,"ritardo":12,"provvedimento":1}])",
            false);
        QCOMPARE(treni.size(), 2);
        QCOMPARE(treni.at(0).categoria, QString("REG"));
        QCOMPARE(treni.at(0).ritardo, 0);
        QCOMPARE(treni.at(0).binarioReale, QString("3"));
        QVERIFY(treni.at(0).effettuato);
        QCOMPARE(treni.at(1).ritardo, 12);
        QVERIFY(treni.at(1).cancellato);
        QVERIFY(!treni.at(1).effettuato);
    }

    void tabelloneArriviUsaOrarioArrivo()
    {
        const auto treni = parseTabellone(
            R"([{"numeroTreno":1,"origine":"TORINO PORTA NUOVA","orarioArrivo":77,"orarioPartenza":88,)"
            R"("arrivato":true,"binarioEffettivoArrivoDescrizione":"5"}])",
            true);
        QCOMPARE(treni.size(), 1);
        QCOMPARE(treni.first().orarioMillis, qint64(77));
        QCOMPARE(treni.first().origine, QString("TORINO PORTA NUOVA"));
        QVERIFY(treni.first().effettuato);
        QCOMPARE(treni.first().binarioReale, QString("5"));
    }

    void righeTabelloneArriviEPartenze()
    {
        const QByteArray json =
            R"([{"numeroTreno":7,"origine":"TORINO PORTA NUOVA","destinazione":"ROMA TERMINI",)"
            R"("orarioArrivo":77,"orarioPartenza":88,"ritardo":4,"binarioProgrammatoPartenzaDescrizione":"3"}])";
        const auto arrivi = righeTabellone(parseTabellone(json, true), true);
        const auto partenze = righeTabellone(parseTabellone(json, false), false);
        QCOMPARE(arrivi.size(), 1);
        QCOMPARE(arrivi.first().stazione(), QString("TORINO PORTA NUOVA"));
        QCOMPARE(arrivi.first().numero(), QString("7"));
        QCOMPARE(arrivi.first().ritardo(), QString("4"));
        QCOMPARE(partenze.first().stazione(), QString("ROMA TERMINI"));
        QCOMPARE(partenze.first().binarioProgrammato(), QString("3"));
    }

    void autocompletaTrenoDaCorse()
    {
        const QList<CorsaTreno> corse = parseCercaNumeroTrenoAutocomplete(
            "2145 - ROMA TERMINI - 15/01/24|2145-S06100-1705311000000\n"
            "riga senza valore\n");
        QCOMPARE(corse.size(), 1);
        QCOMPARE(corse.first().numero, QString("2145"));
        QCOMPARE(corse.first().codiceOrigine, QString("S06100"));
        QCOMPARE(corse.first().descrizioneOrigine, QString("ROMA TERMINI"));
        QCOMPARE(corse.first().millisPartenza, qint64(1705311000000));
    }

    void mappaTrenoInViaggioConFermateSoppresse()
    {
        //15 luglio 2026: a Roma l'ora è UTC+2, quindi 1784104200000 sono le 10:30; campi come nella risposta reale
        AndamentoTreno a;
        QVERIFY(parseAndamentoTreno(R"({"numeroTreno":9723,"categoria":"","categoriaDescrizione":null,
            "compNumeroTreno":" FR 9723","origine":"ROMA TERMINI","destinazione":"FIRENZE SMN","ritardo":30,
            "stazioneUltimoRilevamento":"ROMA TERMINI","oraUltimoRilevamento":1784106000000,
            "arrivato":false,"nonPartito":false,
            "fermate":[
              {"stazione":"ROMA TERMINI","id":"S06100","progressivo":1,"ritardo":0,
               "partenza_teorica":1784104200000,"arrivo_teorico":null,"effettiva":1784106000000,
               "partenzaReale":null,"arrivoReale":null,"binarioProgrammatoPartenzaDescrizione":"3"},
              {"stazione":"BOLOGNA CENTRALE","id":"S05000","progressivo":3,"ritardo":0,
               "partenza_teorica":null,"arrivo_teorico":1784107800000,"effettiva":null},
              {"stazione":"FIRENZE SMN","id":"S06500","progressivo":4,"ritardo":0,
               "partenza_teorica":null,"arrivo_teorico":1784109600000,"effettiva":null,
               "binarioProgrammatoArrivoDescrizione":"9"}],
            "fermateSoppresse":[
              {"stazione":"CAMPO DI MARTE","id":"S06300","progressivo":2,"ritardo":0}]})", a));

        TrenoVT::DatiTreno treno;
        impostaDatiTreno(a, treno);
        QCOMPARE(treno.numeroTreno(), QString("FR 9723"));
        QCOMPARE(treno.statoTreno(), TrenoVT::TrenoInViaggio);
        QCOMPARE(treno.dato(TrenoVT::dtPartenza), QString("ROMA TERMINI"));
        QCOMPARE(treno.dato(TrenoVT::dtOrarioPartenzaProgrammato), QString("10:30"));
        QCOMPARE(treno.dato(TrenoVT::dtOrarioPartenzaReale), QString("11:00"));
        QCOMPARE(treno.dato(TrenoVT::dtOrarioArrivoProgrammato), QString("12:00"));
        //il ritardo per fermata è 0 per le fermate future: vale quello del treno (30 minuti)
        QCOMPARE(treno.dato(TrenoVT::dtOrarioArrivo), QString("12:30"));
        QCOMPARE(treno.dato(TrenoVT::dtRitardoTransito), QString("30 minuti in ritardo"));
        QCOMPARE(treno.dato(TrenoVT::dtBinarioArrivoProgrammato), QString("9"));

        const QList<TrenoVT::Fermata*> fermate = treno.fermate();
        QCOMPARE(fermate.size(), 4);
        QVERIFY(fermate.at(0)->effettuata());
        QVERIFY(fermate.at(1)->soppressa());
        QVERIFY(!fermate.at(1)->effettuata());
        QCOMPARE(fermate.at(2)->oraArrivoProgrammata(), QString("11:30"));
        QCOMPARE(fermate.at(2)->oraArrivoStimata(), QString("12:00"));
        QCOMPARE(fermate.at(3)->oraArrivoStimata(), QString("12:30"));
        QVERIFY(!fermate.at(3)->effettuata());
    }

    void tabelloneSoppressoMostraStato()
    {
        const auto righe = righeTabellone(parseTabellone(
            R"([{"numeroTreno":9651,"categoriaDescrizione":"FR","destinazione":"ROMA TERMINI","codOrigine":"S01700",)"
            R"("dataPartenzaTreno":1784070000000,"orarioPartenza":1784104200000,"ritardo":12,"provvedimento":1},)"
            R"({"numeroTreno":9652,"categoriaDescrizione":"FR","destinazione":"ROMA TERMINI","codOrigine":"S01700",)"
            R"("dataPartenzaTreno":1784070000000,"orarioPartenza":1784104200000,"ritardo":0,"provvedimento":2},)"
            R"({"numeroTreno":9653,"categoriaDescrizione":"FR","destinazione":"ROMA TERMINI","codOrigine":"S01700",)"
            R"("dataPartenzaTreno":1784070000000,"orarioPartenza":1784104200000,"ritardo":0,"provvedimento":0}])",
            false), false);
        QCOMPARE(righe.size(), 3);
        QCOMPARE(righe.at(0).stato(), QString("Soppresso"));
        QCOMPARE(righe.at(1).stato(), QString("Parzialmente soppresso"));
        QVERIFY(righe.at(2).stato().isEmpty());
        QCOMPARE(righe.at(2).orario(), QString("10:30"));
        QCOMPARE(righe.at(2).orarioMillis(), qint64(1784104200000));
    }

    void mappaTrenoCancellato()
    {
        AndamentoTreno a;
        QVERIFY(parseAndamentoTreno(R"({"numeroTreno":1955,"subTitle":"Treno cancellato",
            "origine":"TORINO PORTA NUOVA","destinazione":"MILANO CENTRALE","fermate":[],"fermateSoppresse":[]})", a));

        TrenoVT::DatiTreno treno;
        impostaDatiTreno(a, treno);
        QCOMPARE(treno.statoTreno(), TrenoVT::TrenoCancellato);
        QVERIFY(treno.dato(TrenoVT::dtRitardoTransito).isEmpty());
    }
};

QTEST_MAIN(TstParserJsonViaggiaTreno)
#include "tst_parserjsonviaggiatreno.moc"
