# WordPass local development history

The final code is already published at [`09246ec4738bf4f4122707e8ef20bbbf79ff1510`](https://github.com/masong0508-lab/wordPass/commit/09246ec4738bf4f4122707e8ef20bbbf79ff1510). This supplement preserves the 14 original local commits and both archive branch tips from before publication.

## Files and hashes

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `WordPass-local-development-history-e21dc6f.bundle` | 9,048,911 | `0d8dd270c869609deef6dba9472ab44b49e276df66ba7177690bd712c17445c4` |
| `source-history.bundle` inside the published ZIP | 25,211,672 | `c67aaa8c41ee7d3e0c826759bcbee4046430a0698c52837f3cec1dd7c5878f69` |
| `WordPass-21-language-expanded-09246ec.zip` | 62,372,153 | `1264ff344197ec56303f393098cdf9b4e31e9c5957b5ddcf64650babff666fa7` |

The published ZIP provides the six prerequisite commits listed below. Import its `source-history.bundle` first. [Download the published ZIP](https://github.com/masong0508-lab/wordPass/releases/download/wordpass-expanded-09246ec/WordPass-21-language-expanded-09246ec.zip)

```text
7d4a200b3d018ebc8b230579aceba3f802b37997
1f90b8b4e3e43641a896dbbcdc31c1bb1af0aa2d
3a070bbb047129739a39b14e26424c9a2a4b2d5e
a86857de960c8890caf160a3c36dcd01558eae92
1fea780174fd8cba7433cf9d5ffbdc1075bf487d
05ac36fd9ed4ff4b7906a73d46decedfbcca277b
```

## Restore the two archive branches

Run these commands from the directory containing the published ZIP and the supplemental bundle. They create a separate bare repository.

```sh
set -eu
download_dir=$(pwd -P)
restore_dir=$(mktemp -d "${TMPDIR:-/tmp}/wordpass-restore.XXXXXX")
published_zip="$download_dir/WordPass-21-language-expanded-09246ec.zip"
supplement="$download_dir/WordPass-local-development-history-e21dc6f.bundle"
base="$restore_dir/source-history.bundle"
repo="$restore_dir/restored.git"
unzip -p "$published_zip" source-history.bundle > "$base"
git init --bare "$repo"
git -C "$repo" fetch --no-tags "$base" '+refs/*:refs/*'
git -C "$repo" bundle verify "$supplement"
git -C "$repo" fetch --no-tags "$supplement" \
  refs/heads/archive/local-expansion-e21dc6f:refs/heads/archive/local-expansion-e21dc6f \
  refs/heads/archive/reconciliation-local-aaaa420:refs/heads/archive/reconciliation-local-aaaa420
git -C "$repo" show-ref --verify refs/heads/archive/local-expansion-e21dc6f
git -C "$repo" show-ref --verify refs/heads/archive/reconciliation-local-aaaa420
printf 'Restored repository %s\n' "$repo"
```

The restored heads are `e21dc6fc3598cb99ff16104524a98ef944f90d0e` and `aaaa420a9f700150d668e3750912d4ee3c7d0129`, in the order shown. The package was verified in a fresh bare repository using the published ZIP, and Git recognized all 14 original objects as commits.
