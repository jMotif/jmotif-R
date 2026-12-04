#!/usr/bin/env Rscript
# Regenerates the README's "Memory vs speed" table (section 9.0): find_discords_rra() search
# time by span_cache_mb on dutch_power_demand (n = 35,040).
#
# Install the package from this checkout first, then run from the repository root:
#
#   R CMD INSTALL .
#   Rscript tools/span_budget.R --data <dutch_power_demand.txt> [--repeats 5] [--update-readme]
#
# The data file ships with GrammarViz (data/dutch_power_demand.txt in
# https://github.com/GrammarViz2/grammarviz2_src). Settings: w = 100, p = 4, a = 4, "none",
# 2 discords, seed = 0, so every budget visits candidates in the same order. Each cell is the
# best of --repeats runs. The script stops with an error if any budget reports different
# discords.

budgets <- c(0, 16, 32, 64, 256)

args <- commandArgs(trailingOnly = TRUE)
opt <- function(name, default = NULL) {
  i <- match(name, args)
  if (is.na(i)) default else args[i + 1]
}
data_path <- opt("--data")
if (is.null(data_path)) stop("pass --data <dutch_power_demand.txt>")
repeats <- as.integer(opt("--repeats", "5"))
update <- "--update-readme" %in% args

suppressPackageStartupMessages(library(jmotif))
series <- scan(data_path, quiet = TRUE)

search <- function(mb) {
  find_discords_rra(series, 100, 4, 4, "none", 0.01, 2L, seed = 0L, span_cache_mb = mb)
}

reference <- NULL
best <- numeric(length(budgets))
for (b in seq_along(budgets)) {
  times <- numeric(repeats)
  for (r in seq_len(repeats)) {
    t0 <- proc.time()[["elapsed"]]
    found <- search(budgets[b])
    times[r] <- proc.time()[["elapsed"]] - t0
    if (is.null(reference)) {
      reference <- found
    } else if (!identical(found, reference)) {
      stop(sprintf("budget %g found different discords", budgets[b]))
    }
  }
  best[b] <- min(times)
  cat(sprintf("budget %g: %.2f s\n", budgets[b], best[b]))
}

label <- ifelse(budgets == 0, "0 (off)", ifelse(budgets == 256, "256 (default)", budgets))
rows <- sprintf("| %s | %.1f s |", label, best)

git_sha <- tryCatch(
  system2("git", c("rev-parse", "--short", "HEAD"), stdout = TRUE, stderr = FALSE),
  error = function(e) "unknown", warning = function(w) "unknown")
cpu <- if (file.exists("/proc/cpuinfo")) {
  m <- grep("^model name", readLines("/proc/cpuinfo"), value = TRUE)[1]
  trimws(sub("^[^:]*:", "", m))
} else {
  R.version$arch
}
command <- paste0("Rscript tools/span_budget.R --data <dutch_power_demand.txt>",
                  if (update) " --update-readme" else "")
provenance <- sprintf("_Generated %s by `%s` (jmotif %s (%s), %s, %s; best of %d)._",
                      format(Sys.time(), "%Y-%m-%d %H:%M UTC", tz = "UTC"), command,
                      as.character(packageVersion("jmotif")), git_sha,
                      R.version.string, cpu, repeats)
block <- c("| `span_cache_mb` | search time |", "|---|---:|", rows, "", provenance)
cat("\n", paste(block, collapse = "\n"), "\n", sep = "")

if (update) {
  readme <- readLines("README.md", warn = FALSE)
  s <- grep("<!-- span-budget:start -->", readme, fixed = TRUE)
  e <- grep("<!-- span-budget:end -->", readme, fixed = TRUE)
  if (length(s) != 1 || length(e) != 1 || e < s) {
    stop("README.md needs one <!-- span-budget:start --> ... <!-- span-budget:end --> block")
  }
  writeLines(c(readme[seq_len(s)], block, readme[e:length(readme)]), "README.md")
  cat("\nupdated README.md\n")
}
