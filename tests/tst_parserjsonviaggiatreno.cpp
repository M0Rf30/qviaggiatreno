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
        AndamentoTreno a;
        QVERIFY(parseAndamentoTreno(
            R"({"numeroTreno":9651,"categoriaDescrizione":" FR","origine":"A","destinazione":"C",)"
            R"("ritardo":7,"arrivato":false,)"
            R"("fermate":[)"
            R"({"stazione":"A","id":"S1","progressivo":0,"programmata":1,"effettiva":1,"ritardo":0},)"
            R"({"stazione":"C","id":"S3","progressivo":2,"programmata":3,"ritardo":7}],)"
            R"("fermateSoppresse":[{"stazione":"B","id":"S2","progressivo":1,"programmata":2}]})",
            a));
        QCOMPARE(a.categoria, QString("FR"));
        QCOMPARE(a.ritardo, 7);
        QCOMPARE(a.fermate.size(), 3);
        QCOMPARE(a.fermate.at(1).stazione, QString("B"));
        QVERIFY(a.fermate.at(1).soppressa);
        QVERIFY(!a.fermate.at(2).soppressa);
        QCOMPARE(a.fermate.at(2).ritardo, 7);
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
        //15 gennaio 2024: a Roma l'ora è UTC+1, quindi 1705311000000 sono le 10:30
        AndamentoTreno a;
        QVERIFY(parseAndamentoTreno(R"({"numeroTreno":2145,"categoriaDescrizione":"REG",
            "origine":"ROMA TERMINI","destinazione":"FIRENZE SMN","ritardo":30,
            "stazioneUltimoRilevamento":"ROMA TERMINI","oraUltimoRilevamento":1705312800000,
            "fermate":[
              {"stazione":"ROMA TERMINI","id":"S06100","progressivo":0,"ritardo":0,
               "orarioPartenza":1705311000000,"partenzaReale":1705312800000,
               "binarioProgrammatoPartenzaDescrizione":"3"},
              {"stazione":"FIRENZE SMN","id":"S06500","progressivo":3,"ritardo":15,
               "orarioArrivo":1705316400000,"binarioProgrammatoArrivoDescrizione":"9"}],
            "fermateSoppresse":[
              {"stazione":"CAMPO DI MARTE","id":"S06300","progressivo":2,"ritardo":0}]})", a));

        TrenoVT::DatiTreno treno;
        impostaDatiTreno(a, treno);
        QCOMPARE(treno.numeroTreno(), QString("REG 2145"));
        QCOMPARE(treno.statoTreno(), TrenoVT::TrenoInViaggio);
        QCOMPARE(treno.dato(TrenoVT::dtPartenza), QString("ROMA TERMINI"));
        QCOMPARE(treno.dato(TrenoVT::dtOrarioPartenzaProgrammato), QString("10:30"));
        QCOMPARE(treno.dato(TrenoVT::dtOrarioPartenzaReale), QString("11:00"));
        QCOMPARE(treno.dato(TrenoVT::dtOrarioArrivoProgrammato), QString("12:00"));
        QCOMPARE(treno.dato(TrenoVT::dtOrarioArrivo), QString("12:15"));
        QCOMPARE(treno.dato(TrenoVT::dtRitardoTransito), QString("30 minuti in ritardo"));
        QCOMPARE(treno.dato(TrenoVT::dtBinarioArrivoProgrammato), QString("9"));

        const QList<TrenoVT::Fermata*> fermate = treno.fermate();
        QCOMPARE(fermate.size(), 3);
        QVERIFY(fermate.at(0)->effettuata());
        QVERIFY(fermate.at(1)->soppressa());
        QVERIFY(!fermate.at(1)->effettuata());
        QCOMPARE(fermate.at(2)->oraArrivoStimata(), QString("12:15"));
        QVERIFY(!fermate.at(2)->effettuata());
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
