#include "core/decoding/OwnFormats.h"

#include <QFileInfo>
#include <QSet>

#include "core/decoding/RawSound.h"
#include "core/text/CaseFold.h"

namespace lmp::core::decoding {

const QStringList& ownExtensions()
{
    static const QStringList extensions = QStringLiteral(
        // Lossless.
        ".302,.aif,.aifc,.aiff,.ape,.au,.avr,.bonk,.caf,.daud,.fap,.ircam,.laf,.mac,.nist,.osq,.paf,.pvf,"
        ".rka,.sds,.sdx,.sf,.shn,.snd,.sox,.sph,.tak,.tta,.txw,.w64,.wa,.wv,"
        // Direct Stream Digital.
        ".dff,.dsf,.wsd,"
        // Discs and films.
        ".ac3,.aob,.dts,.dtshd,.eac3,.ec3,.iamf,.mlp,.spdif,.thd,.truehd,"
        // Compressed.
        ".3ga,.aa3,.aacp,.adts,.aea,.apac,.aptx,.aptxhd,.at3,.at9,.dfpwm,.f4a,.latm,.loas,.m2a,.m4b,.m4r,"
        ".mka,.mp+,.mp1,.mp2,.mpa,.mpc,.mpga,.mpp,.msbf,.nsp,.oga,.oma,.omg,.qoa,.ra,.sbc,.spx,.vqe,.vqf,"
        ".vql,.weba,"
        // Speech and phones.
        ".722,.aa,.act,.amr,.awb,.bit,.c2,.dss,.g722,.g723_1,.g728,.g729,.gsm,.hcom,.ilbc,.lbc,.lc3,.mmf,"
        ".qcp,.rco,.rso,.sln,.tco,.voc,.wve,"
        // Tracker music.
        ".669,.amf,.ams,.c67,.dbm,.digi,.dmf,.dsm,.dsym,.dtm,.far,.fmt,.gdm,.ice,.imf,.it,.itp,.j2b,.m15,"
        ".mdl,.med,.mms,.mo3,.mod,.mptm,.mt2,.mtm,.nst,.okt,.oxm,.plm,.psm,.pt36,.ptm,.s3m,.sfx,.sfx2,.st26,"
        ".stk,.stm,.stp,.stx,.symmod,.ult,.umx,.wow,.xm,.xmf,"
        // Music of old consoles and computers.
        ".16sv,.8svx,.ay,.gbs,.gym,.hes,.iff,.kss,.nsf,.nsfe,.sap,.spc,.svx,.vgm,.vgz,"
        // Games.
        ".11c,.44c,.4xa,.5c,.aax,.ace,.acm,.adp,.ads,.adx,.afc,.ahx,.aix,.apc,.apm,.ast,.aud,.bcstm,.bfstm,"
        ".binka,.brp,.brstm,.cdata,.cvg,.dtk,.eam,.fsb,.fwse,.genh,.hca,.kvag,.mca,.msf,.mtaf,.musx,.rsd,"
        ".sbg,.scd,.sdns,.sng,.sol,.son,.ss2,.svag,.svs,.tun,.vag,.vb,.vpk,.way,.xa,.xma,.xmd,.xvag,.xwma")
                                              .split(QLatin1Char(','))
        + rawExtensions();
    return extensions;
}

const QStringList& videoExtensions()
{
    static const QStringList extensions = QStringLiteral(
        ".3g2,.3gp,.amv,.asf,.avi,.cdxl,.dav,.dif,.divx,.dv,.dvr-ms,.f4v,.flv,.gxf,.ivr,.kux,.lxf,.m2ts,.m4v,"
        ".mk3d,.mkv,.mlv,.mov,.mp4,.mpeg,.mpg,.mts,.mtv,.mxf,.mxg,.nsv,.nut,.nuv,.ogm,.ogv,.pmp,.pva,.qt,"
        ".r3d,.rm,.rmvb,.swf,.ts,.ty,.viv,.vivo,.vob,.webm,.wmv,.wtv,.xl,"
        // Games.
        ".4xm,.avs,.bfi,.bik,.bk2,.bmv,.c93,.cak,.cin,.cpk,.dct,.dfa,.duk,.dxa,.fmv,.gdv,.hnm,.imx,.iss,.jv,"
        ".lvf,.mad,.mm,.mods,.moflex,.movie,.mv,.mve,.mvi,.pss,.rl2,.roq,.rpl,.san,.seq,.sfd,.sga,.smk,.smo,"
        ".smv,.snm,.str,.tgq,.tgv,.thp,.tmv,.txd,.usm,.vid,.vmd,.vp6,.vqa,.wc3,.xmv,.yop,.znm")
                                              .split(QLatin1Char(','));
    return extensions;
}

bool isOwnFormat(const QString& filePath)
{
    static const QSet<QString> extensions = [] {
        const QStringList all = ownExtensions() + videoExtensions();
        QSet<QString> own(all.begin(), all.end());
        // Downloaded songs come in these too, and Windows plays them.
        own.remove(QStringLiteral(".webm"));
        return own;
    }();
    return extensions.contains(foldCaseAscii(QStringLiteral(".") + QFileInfo(filePath).suffix()));
}

} // namespace lmp::core::decoding
