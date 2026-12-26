# SAS 9.4 ordinary writer check

On 26 December 2026 SAS Studio OnDemand reported SAS 9.04.01M9P06052025
and UTF-8. The four files from the same native test run were uploaded to
a separate folder. We used tests/compare.sas with hn_dir set directly to
that folder and the input library opened read-only. The reference rows were
created independently in SAS WORK. No user datasets were used.

| File | Rows | Unequal rows | SYSINFO | SYSERR |
| --- | ---: | ---: | ---: | ---: |
| visits0.sas7bdat | 0 | 0 | 0 | 0 |
| visits1.sas7bdat | 1 | 0 | 0 | 0 |
| visits9.sas7bdat | 9 | 0 | 0 | 0 |
| visits5000.sas7bdat | 5000 | 0 | 0 | 0 |

PROC COMPARE used METHOD=ABSOLUTE CRITERION=0. All 5,010 nonempty observations
matched across the four fields, including ordinary missing and .A. For the
empty pair, PROC COMPARE warned that no matching observations were found.
Both tables had zero rows and four variables in common. PROC CONTENTS showed
the following variable order and descriptors in all four files. The table
label was Synthetic visits.

| Name | Type | Bytes | Format | Label |
| --- | --- | ---: | --- | --- |
| visit_id | Numeric | 8 | | Visit ID |
| site | Character | 8 | | Site |
| amount | Numeric | 8 | | Amount |
| visit_day | Numeric | 8 | DATE9. | Visit day |

The first run tried to initialise the read-only automatic macro variable
SYSINFO. We removed that assignment and reran all four comparisons. The
results above are from the corrected run with zero errors and the single
empty-table warning. Check the SAS log as well as the summary line.

This check covers these ordinary files only. It does not establish
compatibility for encrypted writing or other layouts.

## SHA-256 of the local files used in this run

Regenerated files can have different timestamps and hashes.

~~~text
f5ca709f4595334b9e896b7b6f1d5ff4ac9c4e70a267d1727158b42f5b720e1f  visits0.sas7bdat
d59030fcf87974550b8002860a81e8b6c574a5f2ca6f30a2926bacfd293cd756  visits1.sas7bdat
647476a3684a1ae2a724d1ef66da8bd473b72a8ddb4199917417cf39430e0733  visits9.sas7bdat
2ae95fbfac3caa55d849b8e8e820b4ceea3ac08c09a3a670007dd324da946c94  visits5000.sas7bdat
~~~
