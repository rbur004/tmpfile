# frozen_string_literal: true

require_relative "lib/tmpfile/version"

Gem::Specification.new do |spec|
  spec.name = "tmpfile"
  spec.version = TmpFileMod::VERSION
  spec.authors = ["robertburrowes"]
  spec.email = ["r.burrrowes@burrowes.org"]

  spec.summary = "Early ruby c experiment. Building a better tempfile gem"
  spec.description = "Create auto-deleting temporary file using libc fopen, fgets, fgetc, ... semantics."
  spec.homepage = "https://rbur004.github.io/tmpfile/"
  spec.license = "MIT"
  spec.required_ruby_version = ">= 3.1.0"

  spec.metadata["allowed_push_host"] = "https://rubygems.org/"

  spec.metadata["homepage_uri"] = spec.homepage
  spec.metadata["source_code_uri"] = "https://github.com/rbur004/tmpfile"
  spec.metadata["changelog_uri"] = "https://github.com/rbur004/tmpfile/CHANGELOG.md"

  # Specify which files should be added to the gem when it is released.
  # The `git ls-files -z` loads the files in the RubyGem that have been added into git.
  gemspec = File.basename(__FILE__)
  spec.files = IO.popen(%w[git ls-files -z], chdir: __dir__, err: IO::NULL) do |ls|
    ls.readlines("\x0", chomp: true).reject do |f|
      (f == gemspec) ||
        f.start_with?(*%w[bin/ test/ spec/ features/ .git .github appveyor Gemfile])
    end
  end
  spec.bindir = "exe"
  spec.executables = spec.files.grep(%r{\Aexe/}) { |f| File.basename(f) }
  spec.require_paths = ["lib"]
  spec.extensions = ["ext/tmpfile/extconf.rb"]

  # Uncomment to register a new dependency of your gem
  # spec.add_dependency "example-gem", "~> 1.0"

  # For more information and examples about making a new gem, check out our
  # guide at: https://bundler.io/guides/creating_gem.html
end
