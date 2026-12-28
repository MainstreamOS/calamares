/* === This file is part of Calamares - <https://calamares.io> ===
 *
 *   SPDX-FileCopyrightText: 2014 Aurélien Gâteau <agateau@kde.org>
 *   SPDX-FileCopyrightText: 2016 Teo Mrnjavac <teo@kde.org>
 *   SPDX-FileCopyrightText: 2018-2021 Adriaan de Groot <groot@kde.org>
 *   SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   Calamares is Free Software: see the License-Identifier above.
 *
 */

#include "PartitionDialogHelpers.h"

#include "core/PartUtils.h"
#include "core/PartitionCoreModule.h"
#include "gui/CreatePartitionDialog.h"

#include "GlobalStorage.h"
#include "JobQueue.h"
#include "partition/FileSystem.h"
#include "utils/Logger.h"

#include <kpmcore/fs/filesystem.h>

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>

QStringList
standardMountPoints()
{
    QStringList mountPoints { "/", "/boot", "/home", "/opt", "/srv", "/usr", "/var" };
    if ( PartUtils::isEfiSystem() )
    {
        mountPoints << Calamares::JobQueue::instance()->globalStorage()->value( "efiSystemPartition" ).toString();
    }
    mountPoints.removeDuplicates();
    mountPoints.sort();
    return mountPoints;
}

void
standardMountPoints( QComboBox& combo )
{
    combo.clear();
    combo.lineEdit()->setPlaceholderText( QObject::tr( "(no mount point)" ) );
    combo.addItems( standardMountPoints() );
}

void
standardMountPoints( QComboBox& combo, const QString& selected )
{
    standardMountPoints( combo );
    setSelectedMountPoint( combo, selected );
}

QString
selectedMountPoint( QComboBox& combo )
{
    return combo.currentText();
}

void
setSelectedMountPoint( QComboBox& combo, const QString& selected )
{
    if ( selected.isEmpty() )
    {
        combo.setCurrentIndex( -1 );  // (no mount point)
    }
    else
    {
        for ( int i = 0; i < combo.count(); ++i )
        {
            if ( selected == combo.itemText( i ) )
            {
                combo.setCurrentIndex( i );
                return;
            }
        }
        combo.addItem( selected );
        combo.setCurrentIndex( combo.count() - 1 );
    }
}

bool
validateMountPoint( PartitionCoreModule* core, const QString& mountPoint, const QStringList& inUse, const QString& fileSystem, QLabel* label, QPushButton* button )
{
    QString msg;
    bool ok = true;

    if ( inUse.contains( mountPoint ) )
    {
        msg = CreatePartitionDialog::tr( "Mountpoint already in use. Please select another one.", "@info" );
        ok = false;
    }
    else if ( !mountPoint.isEmpty() && !mountPoint.startsWith( '/' ) )
    {
        msg = CreatePartitionDialog::tr( "Mountpoint must start with a <tt>/</tt>.", "@info" );
        ok = false;
    }
    else
    {
        FileSystem::Type selectedFsType;
        PartUtils::canonicalFilesystemName( fileSystem, &selectedFsType );
        // We allow arbitrary unmountable filesystems here since an
        // unmountable filesystem has no mount point associated with it, thus
        // any filesystem restriction we'd find at this point would be
        // irrelevant.
        if ( selectedFsType != FileSystem::Type::Unknown )
        {
            auto& restrictions = core->dirFSRestrictLayout();
            const auto globalFsTypes = restrictions.anyAllowedFSTypes();
            const auto mountPointFsTypes = restrictions.allowedFSTypes( mountPoint, inUse, false );
            const bool allowedForMountPoint
                = s_unmountableFS.contains( selectedFsType ) || mountPointFsTypes.contains( selectedFsType );
            if ( !globalFsTypes.contains( selectedFsType ) || !allowedForMountPoint )
            {
                QStringList allowedFilesystems;
                for ( const auto fsType : globalFsTypes )
                {
                    const bool canUseForSelection = s_unmountableFS.contains( fsType )
                        ? mountPoint.isEmpty()
                        : mountPointFsTypes.contains( fsType );
                    if ( canUseForSelection )
                    {
                        allowedFilesystems.append( Calamares::Partition::prettyNameForFileSystemType( fsType ) );
                    }
                }
                allowedFilesystems.removeDuplicates();
                allowedFilesystems.sort( Qt::CaseInsensitive );

                if ( allowedFilesystems.isEmpty() )
                {
                    msg = CreatePartitionDialog::tr( "No filesystems are allowed for this selection.", "@info" );
                }
                else
                {
                    const QString filesystemList = allowedFilesystems.join( QStringLiteral( ", " ) );
                    if ( mountPoint.isEmpty() )
                    {
                        msg = CreatePartitionDialog::tr( "Choose one of the allowed filesystems (%1).", "@info" )
                                  .arg( filesystemList );
                    }
                    else
                    {
                        msg = CreatePartitionDialog::tr( "%1 only allows these filesystems (%2).", "@info" )
                                  .arg( mountPoint, filesystemList );
                    }
                }

                const QString reason = restrictions.restrictionMessage(
                    globalFsTypes.contains( selectedFsType ) ? mountPoint : QStringLiteral( "any" ) );
                if ( !reason.isEmpty() )
                {
                    msg = reason;
                }
                ok = !restrictions.isEnforced();
            }
        }
    }

    if ( label )
    {
        label->setTextFormat( ok ? Qt::PlainText : Qt::AutoText );
        label->setText( msg );
    }
    if ( button )
    {
        button->setEnabled( ok );
    }
    return ok;
}


PartitionTable::Flags
flagsFromList( const QListWidget& list )
{
    PartitionTable::Flags flags;

    for ( int i = 0; i < list.count(); i++ )
    {
        if ( list.item( i )->checkState() == Qt::Checked )
        {
            flags |= static_cast< PartitionTable::Flag >( list.item( i )->data( Qt::UserRole ).toInt() );
        }
    }

    return flags;
}

void
setFlagList( QListWidget& list, PartitionTable::Flags available, PartitionTable::Flags checked )
{
    int f = 1;
    QString s;
    while ( !( s = PartitionTable::flagName( static_cast< PartitionTable::Flag >( f ) ) ).isEmpty() )
    {
        if ( available & f )
        {
            QListWidgetItem* item = new QListWidgetItem( s );
            list.addItem( item );
            item->setFlags( Qt::ItemIsUserCheckable | Qt::ItemIsEnabled );
            item->setData( Qt::UserRole, f );
            item->setCheckState( ( checked & f ) ? Qt::Checked : Qt::Unchecked );
        }

        f <<= 1;
    }
}
