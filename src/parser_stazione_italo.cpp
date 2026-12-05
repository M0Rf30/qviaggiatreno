#include "parser_stazione_italo.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTime>
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
QString nomeNormalizzato(QString nome)
{
    nome = nome.toCaseFolded().replace("&#039;", "'");
    nome.remove(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}]")));
    //Il nome commerciale Italo e' "Reggio Emilia AV", quello RFI e' Mediopadana.
    if (nome == "reggioemiliamediopadana" || nome == "reggioemiliaavmediopadana"
            || nome == "reggioemiliaav" || nome == "mediopadanaremilia")
        return "reggioemiliaav";
    return nome;
}

bool leggiOggetto(const QByteArray& risposta, QJsonObject& oggetto, QString& errore)
{
    errore.clear();
    QJsonParseError erroreJson;
    const QJsonDocument documento = QJsonDocument::fromJson(risposta, &erroreJson);
    if (erroreJson.error != QJsonParseError::NoError || !documento.isObject())
    {
        errore = QStringLiteral("Risposta JSON stazione Italo non valida: %1").arg(erroreJson.errorString());
        return false;
    }
    oggetto = documento.object();
    return true;
}
}

bool ParserStazioneItalo::leggiStazioni(const QByteArray& risposta, QJsonArray& stazioni, QString& errore)
{
    QJsonObject oggetto;
    if (!leggiOggetto(risposta, oggetto, errore))
        return false;
    if (!oggetto.value("stations").isArray() || oggetto.value("stations").toArray().isEmpty())
    {
        errore = QStringLiteral("Elenco stazioni Italo mancante o non valido");
        return false;
    }
    QJsonArray risultato;
    for (const QJsonValue& valore : oggetto.value("stations").toArray())
    {
        const QJsonObject stazione = valore.toObject();
        if (!valore.isObject() || !stazione.value("isItaloStation").isBool()
                || stazione.value("stationCode").toString().isEmpty() || stazione.value("name").toString().isEmpty())
        {
            errore = QStringLiteral("Dati dell'elenco stazioni Italo non validi");
            return false;
        }
        if (stazione.value("isItaloStation").toBool() && !stazione.value("isItabusStation").toBool()
                && !stazione.value("isMAC").toBool())
            risultato.append(stazione);
    }
    stazioni = risultato;
    return true;
}

QString ParserStazioneItalo::codiceStazione(const QJsonArray& stazioni, const QString& nome)
{
    const QString cercato = nomeNormalizzato(nome);
    QString codice;
    for (const QJsonValue& valore : stazioni)
    {
        const QJsonObject stazione = valore.toObject();
        if (nomeNormalizzato(stazione.value("name").toString()) == cercato)
        {
            const QString trovato = stazione.value("stationCode").toString();
            if (!codice.isEmpty() && codice != trovato)
                return QString();
            codice = trovato;
        }
    }
    return codice;
}

bool ParserStazioneItalo::analizza(const QByteArray& risposta, QString& errore)
{
    QJsonObject oggetto;
    if (!leggiOggetto(risposta, oggetto, errore))
        return false;
    if (!oggetto.value("IsEmpty").isBool())
    {
        errore = QStringLiteral("Campo IsEmpty mancante nel tabellone Italo");
        return false;
    }
    if (oggetto.value("IsEmpty").toBool())
    {
        m_arrivi.clear();
        m_partenze.clear();
        m_aggiornamento.clear();
        return true;
    }
    if (!QTime::fromString(oggetto.value("LastUpdate").toString(), "HH:mm").isValid()
            || !oggetto.value("ListaTreniArrivo").isArray() || !oggetto.value("ListaTreniPartenza").isArray())
    {
        errore = QStringLiteral("Tabellone stazione Italo incompleto");
        return false;
    }
    auto leggiTreni = [](const QJsonArray& elementi, QList<StazioneVT::DatiTreno>& treni)
    {
        for (const QJsonValue& valore : elementi)
        {
            const QJsonObject oggetto = valore.toObject();
            bool numeroValido;
            const QString numero = oggetto.value("Numero").toString();
            const uint numeroTreno = numero.toUInt(&numeroValido);
            const QJsonValue ritardo = oggetto.value("Ritardo");
            const double minuti = ritardo.toDouble();
            const QJsonValue binario = oggetto.value("Binario");
            if (!valore.isObject() || !numeroValido || !numeroTreno
                    || oggetto.value("DescrizioneLocalita").toString().isEmpty()
                    || !QTime::fromString(oggetto.value("OraPassaggio").toString(), "HH:mm").isValid()
                    || !ritardo.isDouble() || minuti < std::numeric_limits<int>::min()
                    || minuti > std::numeric_limits<int>::max() || std::floor(minuti) != minuti
                    || (!binario.isNull() && !binario.isUndefined() && !binario.isString()))
                return false;
            StazioneVT::DatiTreno treno;
            treno.impostaCategoria("Italo");
            treno.impostaNumero(numero);
            treno.impostaCodiceOrigine("Italo");
            treno.impostaStazione(oggetto.value("DescrizioneLocalita").toString());
            treno.impostaOrario(oggetto.value("OraPassaggio").toString());
            treno.impostaBinarioReale(binario.toString());
            treno.impostaRitardo(QString::number(static_cast<int>(minuti)));
            treni.append(treno);
        }
        return true;
    };
    QList<StazioneVT::DatiTreno> arrivi, partenze;
    if (!leggiTreni(oggetto.value("ListaTreniArrivo").toArray(), arrivi)
            || !leggiTreni(oggetto.value("ListaTreniPartenza").toArray(), partenze))
    {
        errore = QStringLiteral("Dati dei treni del tabellone Italo non validi");
        return false;
    }
    m_arrivi = arrivi;
    m_partenze = partenze;
    m_aggiornamento = oggetto.value("LastUpdate").toString();
    return true;
}

QList<StazioneVT::DatiTreno> ParserStazioneItalo::unisci(const QList<StazioneVT::DatiTreno>& viaggiatreno,
                                                       const QList<StazioneVT::DatiTreno>& italo)
{
    QList<StazioneVT::DatiTreno> risultato = viaggiatreno;
    for (const StazioneVT::DatiTreno& treno : italo)
    {
        //Sostituisce solo un eventuale Italo gia' presente, non treni di altri gestori.
        for (qsizetype i = risultato.size(); i > 0; --i)
            if (risultato.at(i - 1).numero() == treno.numero()
                    && (risultato.at(i - 1).categoria().compare("Italo", Qt::CaseInsensitive) == 0
                        || risultato.at(i - 1).categoria().compare("NTV", Qt::CaseInsensitive) == 0))
                risultato.removeAt(i - 1);
        risultato.append(treno);
    }
    auto orario = [](const StazioneVT::DatiTreno& treno)
    {
        const QString testo = treno.orario().trimmed();
        const QTime ora = QTime::fromString(testo, "H:mm");
        return ora.isValid() ? ora.msecsSinceStartOfDay() : std::numeric_limits<int>::max();
    };
    std::stable_sort(risultato.begin(), risultato.end(), [&orario](const StazioneVT::DatiTreno& a,
                                                                 const StazioneVT::DatiTreno& b)
    {
        return orario(a) < orario(b);
    });
    return risultato;
}
