# Miniforge provides the conda-forge distribution used by the GitHub Actions job.
FROM quay.io/condaforge/miniforge3:latest

# Add vim for diagnosis purposes
RUN apt-get update && apt-get install -y --no-install-recommends vim && rm -rf /var/lib/apt/lists/*

# Keep dependency installation cacheable across source changes. The environment
# file is also used by setup-miniconda in .github/workflows/cmake-build-test.yml.
COPY environment.yml /tmp/owplog-environment.yml
RUN conda env create --solver libmamba --file /tmp/owplog-environment.yml

# Copy the working tree so the job starts in a writable checkout with its own
# build directory and can create the logs configured by log_config.json.
WORKDIR /workspace/owplog
COPY . .

CMD ["/bin/bash", "scripts/run-cmake-ci.sh"]
