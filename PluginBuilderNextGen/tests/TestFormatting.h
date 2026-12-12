// Copyright (C) 2026 Mecanes.
// SPDX-License-Identifier: MIT
#pragma once

#include "core/model/BuildTypes.h"

#include <QTest>

/*!
 * \file TestFormatting.h
 * \brief QTest value formatters for the core enums.
 *
 * EN: Without these, a failing QCOMPARE on a TaskStatus prints two opaque
 *     integers. With them the failure reads
 *     "Actual: failed / Expected: cancelled", which is the difference between
 *     a test that reports a bug and a test that merely says something is off.
 *
 * FR: Sans elles, un QCOMPARE en echec sur un TaskStatus affiche deux entiers
 *     opaques. Avec elles, l'echec se lit
 *     "Actual: failed / Expected: cancelled" -- toute la difference entre un
 *     test qui signale un bug et un test qui dit juste que quelque chose cloche.
 */

namespace QTest {

// EN: Specializations for the five enums printed by QCOMPARE: job and task
// EN: status, priority, build profile and log level.
// FR: Specialisations pour les cinq enumerees affiches par QCOMPARE : statut de
// FR: job et de tache, priorite, profil de build et niveau de journal.
template <> inline char *toString(const pb::JobStatus &v)
{ return qstrdup(pb::toKey(v).toUtf8().constData()); }

template <> inline char *toString(const pb::TaskStatus &v)
{ return qstrdup(pb::toKey(v).toUtf8().constData()); }

template <> inline char *toString(const pb::Priority &v)
{ return qstrdup(pb::toKey(v).toUtf8().constData()); }

template <> inline char *toString(const pb::BuildProfile &v)
{ return qstrdup(pb::toKey(v).toUtf8().constData()); }

template <> inline char *toString(const pb::LogLevel &v)
{ return qstrdup(pb::toKey(v).toUtf8().constData()); }

} // namespace QTest
