/* === This file is part of Calamares - <https://calamares.io> ===
 *
 *   SPDX-FileCopyrightText: 2026 Kel Modderman <kelvmod@gmail.com>
 *   SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   Calamares is Free Software: see the License-Identifier above.
 *
 */

#include "DracutLuksCfgJob.h"

#include "GlobalStorage.h"
#include "JobQueue.h"
#include "utils/Logger.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class DracutLuksCfgTests : public QObject
{
    Q_OBJECT
public:
    DracutLuksCfgTests() {}
    ~DracutLuksCfgTests() override {}

private Q_SLOTS:
    void initTestCase();

    void testKeyfile_data();
    void testKeyfile();
};

void
DracutLuksCfgTests::initTestCase()
{
    Logger::setupLogLevel( Logger::LOGDEBUG );
    cDebug() << "DracutLuksCfg test started.";

    if ( !Calamares::JobQueue::instance() )
    {
        (void)new Calamares::JobQueue();
    }
}

void
DracutLuksCfgTests::testKeyfile_data()
{
    QTest::addColumn< bool >( "separateBoot" );
    QTest::addColumn< bool >( "keyfile" );
    QTest::addColumn< bool >( "wantKeyfile" );

    QTest::newRow( "key file" ) << false << true << true;
    QTest::newRow( "no key file" ) << false << false << false;
    QTest::newRow( "unencrypted /boot" ) << true << true << false;
}

void
DracutLuksCfgTests::testKeyfile()
{
    QFETCH( bool, separateBoot );
    QFETCH( bool, keyfile );
    QFETCH( bool, wantKeyfile );

    QTemporaryDir root( QDir::tempPath() + QStringLiteral( "/test-root-XXXXXX" ) );
    QVERIFY( root.isValid() );
    if ( keyfile )
    {
        QFile f( root.filePath( QStringLiteral( "crypto_keyfile.bin" ) ) );
        QVERIFY( f.open( QIODevice::WriteOnly ) );
    }

    QVariantList partitions { QVariantMap { { QStringLiteral( "mountPoint" ), QStringLiteral( "/" ) },
                                            { QStringLiteral( "luksMapperName" ), QStringLiteral( "luks-root" ) } } };
    if ( separateBoot )
    {
        partitions.append( QVariantMap { { QStringLiteral( "mountPoint" ), QStringLiteral( "/boot" ) } } );
    }

    Calamares::GlobalStorage* gs = Calamares::JobQueue::instance()->globalStorage();
    gs->insert( QStringLiteral( "rootMountPoint" ), root.path() );
    gs->insert( QStringLiteral( "partitions" ), partitions );

    DracutLuksCfgJob job;
    QVERIFY( job.exec() );

    QFile conf( root.filePath( QStringLiteral( "etc/dracut.conf.d/calamares-luks.conf" ) ) );
    QVERIFY( conf.open( QIODevice::ReadOnly | QIODevice::Text ) );
    const QString text = QString::fromUtf8( conf.readAll() );
    QVERIFY( text.contains( QStringLiteral( "install_items+=\" /etc/crypttab " ) ) );
    QCOMPARE( text.contains( QStringLiteral( "/crypto_keyfile.bin" ) ), wantKeyfile );
}

QTEST_GUILESS_MAIN( DracutLuksCfgTests )

#include "utils/moc-warnings.h"

#include "Tests.moc"
