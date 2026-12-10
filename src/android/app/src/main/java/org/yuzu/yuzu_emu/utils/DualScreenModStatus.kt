// SPDX-License-Identifier: GPL-3.0-or-later
package org.yuzu.yuzu_emu.utils

import com.fasterxml.jackson.module.kotlin.jacksonObjectMapper
import java.io.File
import java.math.BigInteger
import org.yuzu.yuzu_emu.model.DualScreenModRelease

/** Unknown versions never claim an update: manually installed/private builds may be newer. */
object DualScreenModStatus {
    enum class State { MISSING, UPDATE_AVAILABLE, CURRENT, UNKNOWN }
    private val mapper = jacksonObjectMapper()
    private val versionPattern = Regex("""(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?""")

    fun releaseVersion(release: DualScreenModRelease): String? {
        val asset = release.assetName.removeSuffix(".dsmod.zip")
        return Regex("""-(\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?)$""")
            .find(asset)?.groupValues?.get(1)
            ?: Regex("""(?:^|[-v])(\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?)$""")
                .find(release.tag)?.groupValues?.get(1)
    }

    fun compareVersions(left: String, right: String): Int? {
        val a = versionPattern.matchEntire(left) ?: return null
        val b = versionPattern.matchEntire(right) ?: return null
        for (i in 1..3) {
            val difference = BigInteger(a.groupValues[i]).compareTo(BigInteger(b.groupValues[i]))
            if (difference != 0) return difference
        }
        val ap = a.groupValues[4]; val bp = b.groupValues[4]
        if (ap == bp) return 0
        if (ap.isEmpty()) return 1
        if (bp.isEmpty()) return -1
        val aa = ap.split('.'); val bb = bp.split('.')
        for (i in 0 until minOf(aa.size, bb.size)) {
            val an = aa[i].toBigIntegerOrNull(); val bn = bb[i].toBigIntegerOrNull()
            val difference = when {
                an != null && bn != null -> an.compareTo(bn)
                an != null -> -1
                bn != null -> 1
                else -> aa[i].compareTo(bb[i])
            }
            if (difference != 0) return difference
        }
        return aa.size.compareTo(bb.size)
    }

    /**
     * Two companion packages can exist for one game (a separate author's line next to the
     * original). A package line is the <Name> of its published "<TITLEID>-<Name>-<version>"
     * asset, lowercased; an installed package belongs to a line by its "<Name>-<version>" add-on
     * folder or by its package.json name (letters, digits and "_"), compared without case.
     */
    private val publishedAsset =
        Regex("""^[0-9A-Fa-f]{16}-([A-Za-z0-9_]+)-\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?\.dsmod\.zip$""")
    private val folderVersion =
        Regex("""-\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$""")

    fun releaseLine(release: DualScreenModRelease): String? =
        publishedAsset.matchEntire(release.assetName)?.groupValues?.get(1)?.lowercase()

    /** The lines an installed package may belong to, best first. */
    fun installedLines(folder: String?, name: String?): List<String> = listOfNotNull(
        folder?.let { folderVersion.replace(it, "") }?.takeIf { it != folder && it.isNotEmpty() }
            ?.lowercase(),
        name?.filter { it in 'A'..'Z' || it in 'a'..'z' || it in '0'..'9' || it == '_' }
            ?.take(64)?.lowercase()?.takeIf { it.isNotEmpty() }
    ).distinct()

    /**
     * The newest version per title ("<TITLEID>") and per package line ("<TITLEID>/<line>") of
     * [releases], which are sorted newest first.
     */
    fun latestVersions(releases: List<DualScreenModRelease>): Map<String, String> {
        val newest = mutableMapOf<String, String?>()
        for (release in releases) {
            val titleId = DualScreenModRepository.titleIdForAsset(release.assetName) ?: continue
            val version = releaseVersion(release)
            // The newest release decides, even without a readable version (as before lines).
            for (key in listOfNotNull(titleId, releaseLine(release)?.let { "$titleId/$it" })) {
                if (key !in newest) newest[key] = version
            }
        }
        return newest.filterValues { it != null }.mapValues { it.value!! }
    }

    /** The per-line entries of [latestVersions] for [titleId], keyed by line. */
    fun lineVersions(versions: Map<String, String>, titleId: String): Map<String, String> =
        versions.filterKeys { it.startsWith("$titleId/") }.mapKeys { it.key.substringAfter('/') }

    /** An installed companion: its add-on [folder] name (null when unknown) and package.json. */
    data class Installed(val folder: String?, val packageJson: String?)

    /** Each entry represents an installed manifest and its optional package metadata. */
    fun evaluate(
        packages: List<String?>,
        titleId: String,
        latest: String?,
        lines: Map<String, String> = emptyMap()
    ): State = evaluateInstalled(packages.map { Installed(null, it) }, titleId, latest, lines)

    /**
     * An installed package is compared with the newest release of its own line ([lines]); a
     * package whose line has no release falls back to the title's newest release ([latest]), so
     * another package for the same game never counts as its update.
     */
    fun evaluateInstalled(
        packages: List<Installed>,
        titleId: String,
        latest: String?,
        lines: Map<String, String> = emptyMap()
    ): State {
        if (packages.isEmpty()) return State.MISSING
        val checks = packages.map { installed ->
            val json = runCatching { mapper.readTree(installed.packageJson ?: return@runCatching null) }
                .getOrNull()
                ?.takeIf {
                    it.path("title_id").asText().equals(titleId, true) &&
                        it.path("type").asText() == "dual-screen-mod"
                }
            val version = json?.path("version")?.asText()?.takeIf { versionPattern.matches(it) }
            val name = json?.path("name")?.takeIf { it.isTextual }?.asText()
            val target = installedLines(installed.folder, name).firstNotNullOfOrNull { lines[it] }
                ?: latest
            version to target?.takeIf { versionPattern.matches(it) }
        }
        if (checks.any { (version, target) ->
                version != null && target != null && (compareVersions(version, target) ?: -1) >= 0
            }
        ) {
            return State.CURRENT
        }
        if (checks.any { (version, target) -> version == null || target == null }) return State.UNKNOWN
        return State.UPDATE_AVAILABLE
    }

    fun scan(
        directory: File,
        titleId: String,
        latest: String?,
        lines: Map<String, String> = emptyMap()
    ): State {
        if (directory.exists() && directory.listFiles() == null) return State.UNKNOWN
        return evaluateInstalled(installedPackages(directory), titleId, latest, lines)
    }

    /** The package lines of the companions installed in [directory]. */
    fun installedLines(directory: File): Set<String> =
        installedPackages(directory).flatMap { installed ->
            val name = runCatching {
                mapper.readTree(installed.packageJson ?: return@runCatching null)
                    .path("name").takeIf { it.isTextual }?.asText()
            }.getOrNull()
            installedLines(installed.folder, name)
        }.toSet()

    /** The add-on folders of [directory] that hold a dual-screen manifest. */
    fun installedPackages(directory: File): List<Installed> =
        directory.listFiles().orEmpty().filter {
            !it.name.startsWith(".") && File(it, "dualscreen/manifest.json").isFile
        }.map { folder ->
            Installed(
                folder.name,
                runCatching {
                    File(folder, "package.json").takeIf { it.length() in 1..1048576 }
                        ?.readText()
                }.getOrNull()
            )
        }
}
